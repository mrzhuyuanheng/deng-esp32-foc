#include "motor_runtime.hpp"
#include "example_config.hpp"
#include "current_sense_settings.hpp"
#include "sdkconfig.h"
#include "bsp/esp-bsp.h"
#include "driver/i2c_master.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

namespace foc::detail {
namespace {
// 包装真实读取，不增加 I2C 访问，也不修改上游组件。
class TimedAS5600 : public AS5600
{
public:
    using AS5600::AS5600;
    DurationStats reads;
    uint64_t failures = 0;

    float getSensorAngle() override
    {
        const auto started = esp_timer_get_time();
        const float angle = AS5600::getSensorAngle();
        reads.record(esp_timer_get_time() - started);
        if (!std::isfinite(angle) || angle < 0) {
            ++failures;
        }
        return angle;
    }
};

// 每轴的原生对象与目标。optional 只预留存储，emplace 时才真正构造对象。
// 开环不构造 sensor，电压模式不构造 current；控制循环中不重建对象。
// 成员按逆序销毁，motor 必须先于它借用的 current/sensor/driver 销毁。
struct Axis
{
    std::optional<BLDCDriver3PWM> driver;
    std::optional<TimedAS5600> sensor;
    std::optional<InlineCurrentSense> current;
    std::optional<BLDCMotor> motor;
    float target = 0; // 输入目标；单位由配置决定，未做位置误差换算。
};

struct MotorRuntime
{
    ExampleConfig config;
    Axis axes[BSP_MOTOR_AXIS_COUNT];
    DurationStats periods, steps, apply_latency;
    int64_t previous_loop_us = 0;
    uint64_t missed_periods = 0;
    uint32_t applied_sequence = 0;
};

MotorRuntime& runtime()
{
    static MotorRuntime instance;
    return instance;
}

void clear_control_diagnostics()
{
    auto& context = runtime();
    context.periods = {};
    context.steps = {};
    context.apply_latency = {};
    context.missed_periods = 0;
    // 保留上一轮时间，不能漏掉包含清零命令的控制间隔。
    for (unsigned i = 0; i < context.config.axes; ++i) {
        if (context.axes[i].sensor) {
            context.axes[i].sensor->reads = {};
            context.axes[i].sensor->failures = 0;
        }
    }
}

// i2c_bus v2 在创建前先用 i2c_master_get_bus_handle 探测端口是否已占用，
// 未占用时会打印 "this port has not been initialized" 的错误级日志（无害但误导）。
// 这里先用新驱动把总线建好，探测命中后直接复用外部句柄，日志不再出现。
// 句柄按端口缓存；对象存活至复位，与传感器/电机一致，不做删除。
i2c_master_bus_handle_t shared_i2c_bus[I2C_NUM_MAX] = {};

bool ensure_i2c_bus(i2c_port_t port, gpio_num_t scl, gpio_num_t sda)
{
    if (shared_i2c_bus[port]) {
        return true;
    }
    i2c_master_bus_config_t bus = {};
    bus.i2c_port = port;
    bus.scl_io_num = scl;
    bus.sda_io_num = sda;
    bus.clk_source = I2C_CLK_SRC_DEFAULT;
    bus.glitch_ignore_cnt = 7; // 与 AS5600 组件内部配置一致。
    bus.flags.enable_internal_pullup = true;
    return i2c_new_master_bus(&bus, &shared_i2c_bus[port]) == ESP_OK;
}

bool init_axis(unsigned axis_index,
               const bsp_axis_config_t& pins,
               const idf::CurrentSenseSettings& sense_settings)
{
    auto& context = runtime();
    auto& axis = context.axes[axis_index];

    // 1. 按需初始化编码器。总线由运行时预建，AS5600 复用现有句柄。
    if (context.config.motion != MotionControlType::velocity_openloop) {
        const auto i2c_port = static_cast<i2c_port_t>(pins.i2c_port);
        if (!ensure_i2c_bus(i2c_port,
                            static_cast<gpio_num_t>(pins.scl),
                            static_cast<gpio_num_t>(pins.sda))) {
            std::printf("M%u I2C bus failed\n", axis_index);
            return false;
        }
        axis.sensor.emplace(i2c_port,
                            static_cast<gpio_num_t>(pins.scl),
                            static_cast<gpio_num_t>(pins.sda));
        // 控制周期 1ms 时，默认速度差分窗口只有 1 LSB/ms（≈1.5 rad/s 台阶），
        // 速度环和阻尼项吃到的全是量化噪声。用 10ms 窗口把台阶降到 0.15 rad/s。
        axis.sensor->min_elapsed_time = 0.010f;
        axis.sensor->init();
        const float angle = axis.sensor->getSensorAngle();
        if (!std::isfinite(angle) || angle < 0) {
            std::printf("M%u AS5600 failed\n", axis_index);
            return false;
        }
    }

    // 2. 建立 PWM 驱动并保持关闭；轴编号同时选择对应的 MCPWM 组。
    axis.driver.emplace(pins.pwm[0], pins.pwm[1], pins.pwm[2]);
    axis.driver->voltage_power_supply = CONFIG_FOC_BUS_MV / 1000.0f;
    axis.driver->voltage_limit = axis.driver->voltage_power_supply;
    if (!axis.driver->init(static_cast<int>(axis_index))) {
        std::printf("M%u PWM failed\n", axis_index);
        return false;
    }
    axis.driver->disable();

    // 3. 关联原生对象并设置控制参数，此时仍未开启共享电源。
    axis.motor.emplace(axis_index == 0 ? CONFIG_FOC_POLE_PAIRS_M0 : CONFIG_FOC_POLE_PAIRS_M1);
    auto& motor = *axis.motor;
    motor.linkDriver(&*axis.driver);
    if (axis.sensor) {
        motor.linkSensor(&*axis.sensor);
    }
    detail::configure_motor(motor, context.config);

    // 4. 电流模式才配置 ADC。引脚在构造时传入，init 内部读取零电流偏置。
    if (context.config.torque == TorqueControlType::foc_current) {
        axis.current.emplace(sense_settings.shunt_ohms,
                             sense_settings.gain,
                             pins.current_adc[0],
                             pins.current_adc[1]);
        axis.current->linkDriver(&*axis.driver);
        if (!axis.current->init()) {
            std::printf("M%u current sense failed\n", axis_index);
            return false;
        }

        // offset 单位为 V；区间检查只排除明显异常，不能证明模块/相序正确。
        if (!std::isfinite(axis.current->offset_ia) || !std::isfinite(axis.current->offset_ib) ||
            axis.current->offset_ia < 0.3f || axis.current->offset_ia > 3.0f ||
            axis.current->offset_ib < 0.3f || axis.current->offset_ib > 3.0f) {
            std::printf("M%u invalid current offsets\n", axis_index);
            return false;
        }

        motor.linkCurrentSense(&*axis.current);
        std::printf("M%u shunt=%.3f mOhm gain=%.3f offsets=%.6f,%.6f V\n",
                    axis_index,
                    static_cast<double>(sense_settings.shunt_ohms) * 1000.0,
                    static_cast<double>(sense_settings.gain),
                    static_cast<double>(axis.current->offset_ia),
                    static_cast<double>(axis.current->offset_ib));
    }

    // 5. motor.init 内部会 enable，因此成功后再 disable，等待各轴一起完成初始化。
    if (!motor.init()) {
        std::printf("M%u motor initialization failed\n", axis_index);
        return false;
    }
    motor.disable();
    return true;
}

bool calibrate()
{
    auto& context = runtime();
    if (bsp_motor_gate_enable(bsp_motor_gate_generation()) != ESP_OK) {
        stop_motors();
        return false;
    }

    // GPIO12 控制驱动电源；等待电源稳定后才执行对齐。
    vTaskDelay(pdMS_TO_TICKS(20));

    // 双轴也逐个校准，避免一个转子对齐时另一个轴继续输出。
    if (context.config.motion != MotionControlType::velocity_openloop) {
        for (unsigned axis_index = 0; axis_index < context.config.axes; ++axis_index) {
            auto& motor = *context.axes[axis_index].motor;
            motor.enable();
            if (!motor.initFOC()) {
                stop_motors();
                // 原生 SimpleFOC 调试输出默认静默，这里补充最常见原因：
                // 校准电压不足时 alignSensor/alignCurrentSense 会失败。
                std::printf("M%u calibration failed; shared gate disabled "
                            "(align voltage %ld mV; raise FOC_ALIGN_MV if rotor/sensor/current alignment fails)\n",
                            axis_index,
                            static_cast<long>(CONFIG_FOC_ALIGN_MV));
                return false;
            }
            motor.disable(); // 当前轴校准完先禁用，再处理下一轴。
        }
    }

    // 所有校准都成功后，才一起进入运行状态。
    for (unsigned axis_index = 0; axis_index < context.config.axes; ++axis_index) {
        context.axes[axis_index].motor->enable();
    }
    return true;
}

} // namespace

void stop_motors()
{
    auto& context = runtime();
    bsp_motor_gate_disable();
    for (unsigned axis_index = 0; axis_index < context.config.axes; ++axis_index) {
        context.axes[axis_index].motor->disable();
    }
}

Snapshot capture_motor_snapshot()
{
    auto& context = runtime();
    Snapshot snapshot;
    snapshot.gate = bsp_motor_gate_is_enabled();
    snapshot.periods = context.periods;
    snapshot.steps = context.steps;
    snapshot.apply_latency = context.apply_latency;
    snapshot.missed_periods = context.missed_periods;
    snapshot.applied_sequence = context.applied_sequence;
    for (unsigned i = 0; i < context.config.axes; ++i) {
        const auto& axis = context.axes[i];
        const auto& motor = *axis.motor;
        snapshot.axes[i] = {axis.target,
                            motor.target,
                            motor.shaft_angle,
                            motor.shaft_velocity,
                            motor.current_sp,
                            motor.current.q,
                            motor.current.d,
                            motor.voltage.q,
                            axis.current.has_value()};
        if (axis.sensor) {
            snapshot.reads[i] = axis.sensor->reads;
            snapshot.failures[i] = axis.sensor->failures;
        }
    }
    return snapshot;
}

bool initialize_motors(const ExampleConfig& requested)
{
    auto& context = runtime();
    if (!detail::valid_config(requested)) {
        std::puts("invalid FOC example configuration");
        return false;
    }
    context.config = requested;
    const auto& config = context.config;

    const auto& board = *bsp_board_get_config();
    const auto sense_settings = idf::current_sense_settings(board);
    if (CONFIG_FOC_OUTPUT_MV > CONFIG_FOC_BUS_MV / 2 ||
        CONFIG_FOC_ALIGN_MV > CONFIG_FOC_OUTPUT_MV ||
        (config.torque == TorqueControlType::foc_current && !sense_settings.valid())) {
        std::puts("invalid current-sense or voltage configuration");
        return false;
    }
    std::printf("%s: automatic startup; calibration may move the rotors\n", config.name);

    // 阶段二：关使能时初始化所有轴，再统一上电并逐轴校准。
    for (unsigned axis_index = 0; axis_index < config.axes; ++axis_index) {
        if (!init_axis(axis_index, board.axes[axis_index], sense_settings)) {
            return false;
        }
    }
    // 原生 SimpleFOC 的错误/警告默认静默；仅在校准期间临时启用，
    // 失败时能看到 alignSensor/alignCurrentSense 的具体原因。
    // 控制循环阶段关闭，避免串口写入占用 1ms 控制周期。
    SimpleFOCDebug::enable(&Serial);
    const bool calibrated = calibrate();
    SimpleFOCDebug::enable(nullptr);
    if (!calibrated) {
        return false;
    }

    clear_control_diagnostics();
    return true;
}

void run_control_loop(RuntimeExchange& exchange, void (*service_commands)())
{
    auto& context = runtime();
    const auto& config = context.config;
    // 阶段四：独占控制对象的循环。开环计时从启动完成开始，目标为零也计时。
    const int64_t started_us = esp_timer_get_time();
    TickType_t wake_tick = xTaskGetTickCount();
    uint32_t submitted_sequence = 0;
    int64_t submitted_at_us = 0;
    while (true) {
        const auto request = exchange.consume_targets();
        const auto sequence = request.sequence;
        const auto received_us = request.received_us;
        for (unsigned i = 0; i < config.axes; ++i) {
            context.axes[i].target = request.values[i];
        }
        if (request.reset_diagnostics) {
            clear_control_diagnostics();
        }
        const int64_t loop_us = esp_timer_get_time();
        if (context.previous_loop_us) {
            context.periods.record(loop_us - context.previous_loop_us);
        }
        context.previous_loop_us = loop_us;
        if (config.motion == MotionControlType::velocity_openloop &&
            esp_timer_get_time() - started_us > CONFIG_FOC_OPENLOOP_TIMEOUT_MS * 1000LL) {
            exchange.stop_accepting();
            stop_motors();
            exchange.publish(capture_motor_snapshot());
            std::puts("open-loop time limit reached; reset to run again");
            return;
        }

        for (unsigned axis_index = 0; axis_index < config.axes; ++axis_index) {
            auto& axis = context.axes[axis_index];
            auto& motor = *axis.motor;

            // 原生 2.4 在 loopFOC 中更新相电压；开环同样需要此调用。
            // 电流模式还会在此读取 ADC、计算 Id/Iq，再运行 PI。
            const bool immediate = config.move_before_foc &&
                                   config.motion == MotionControlType::torque &&
                                   config.target_mapping == TargetMapping::direct;
            if (immediate) {
                motor.move(axis.target);
            }
            motor.loopFOC();

            float target = axis.target;
            // 12 位编码器量化 + 静摩擦会在目标附近形成黏滑极限环：
            // 误差小时的输出力矩低于静摩擦，转子不动；力矩随误差积累，
            // 超过静摩擦后滑过目标，反向重复，表现为小幅左右摆动。
            // 死区内不再输出修正，换取位置精度（±死区）与静止。
            const float deadband = CONFIG_FOC_POSITION_DEADBAND_MILLI / 1000.0f;
            if (config.target_mapping != TargetMapping::direct) {
                // 输入是绝对位置 rad；用位置误差直接产生限幅电压/电流。
                // 这条路径不走原生 angle 模式的位置—速度级联。
                // 速度阻尼抑制到位过冲与扰动振荡：纯 P 在低摩擦转子上
                // 会形成过冲—反向饱和的极限环（参照 DengFOC 力位模式的 D 项）。
                motor.shaft_angle = motor.shaftAngle();
                const float bound = config.target_mapping == TargetMapping::position_to_voltage
                                        ? motor.voltage_limit
                                        : motor.current_limit;
                const float error = target - motor.shaft_angle;
                // 死区内只保留速度阻尼：输出 0 会让低摩擦转子惯性滑过死区、
                // 带速度冲出另一侧，形成跨死区的摆动；阻尼项主动刹停。
                target = std::fabs(error) < deadband
                             ? std::clamp(-motor.shaft_velocity * CONFIG_FOC_POSITION_D_MILLI / 1000.0f,
                                          -bound,
                                          bound)
                             : std::clamp(error * CONFIG_FOC_POSITION_P_MILLI / 1000.0f -
                                              motor.shaft_velocity * CONFIG_FOC_POSITION_D_MILLI / 1000.0f,
                                          -bound,
                                          bound);
            } else if (config.motion == MotionControlType::angle && deadband > 0) {
                // 原生位置—速度级联：死区内把当前角度作为目标，
                // 速度环输出 0 并由积分器保持零速，同样抑制黏滑摆动。
                if (std::fabs(target - motor.shaft_angle) < deadband) {
                    target = motor.shaft_angle;
                }
            }

            if (!immediate) {
                motor.move(target);
            }
        }

        // 原生2.4含开环在内均由loopFOC写PWM；后置move目标下一轮才真正输出。
        const bool applied_now = config.move_before_foc;
        const uint32_t foc_sequence = applied_now ? sequence : submitted_sequence;
        const int64_t foc_received_us = applied_now ? received_us : submitted_at_us;
        if (config.async_console && foc_sequence != context.applied_sequence) {
            context.apply_latency.record(esp_timer_get_time() - foc_received_us);
            context.applied_sequence = foc_sequence;
        }
        submitted_sequence = sequence;
        submitted_at_us = received_us;
        // 异步模式只发布快照；同步模式保留原有控制顺序。
        context.steps.record(esp_timer_get_time() - loop_us);
        exchange.publish(capture_motor_snapshot());
        if (service_commands) {
            service_commands();
        }

        if (config.async_console) {
            const TickType_t now = xTaskGetTickCount();
            if (detail::missed_deadline(now, wake_tick, pdMS_TO_TICKS(1))) {
                ++context.missed_periods;
                wake_tick = now; // 不追赶已错过的周期，保证其他任务有运行机会。
            }
            vTaskDelayUntil(&wake_tick, pdMS_TO_TICKS(1));
        } else {
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
}

} // namespace foc::detail
