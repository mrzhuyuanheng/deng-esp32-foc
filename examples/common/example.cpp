#include "example.hpp"
#include "example_config.hpp"
#include "current_sense_settings.hpp"
#include "sdkconfig.h"
#include "bsp/esp-bsp.h"
#include "driver/uart_vfs.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

namespace foc {
namespace {
// 每轴的原生对象与目标。optional 只预留存储，emplace 时才真正构造对象。
// 开环不构造 sensor，电压模式不构造 current；控制循环中不重建对象。
// 成员按逆序销毁，motor 必须先于它借用的 current/sensor/driver 销毁。
struct Axis
{
    std::optional<BLDCDriver3PWM> driver;
    std::optional<AS5600> sensor;
    std::optional<InlineCurrentSense> current;
    std::optional<BLDCMotor> motor;
    float target = 0; // 输入目标；单位由配置决定，未做位置误差换算。
};

// 唯一任务拥有全部状态；Commander 回调也在该任务执行，无跨任务目标同步。
struct Runtime
{
    ExampleConfig config;
    Axis axes[BSP_MOTOR_AXIS_COUNT];
    Commander command{Serial, '\n', true};
    bool run_called = false; // 阻止初始化失败或超时后重复创建原生外设。
};

Runtime& runtime()
{
    // 静态生命周期保证 Commander 回调借用的对象在 run 返回后也不会悬空。
    static Runtime instance;
    return instance;
}

// 原生 Commander 负责读串口、组行和分发；这里只处理目标范围和状态输出。
void set_target(unsigned axis_index, char *args)
{
    auto& context = runtime();
    auto& target = context.axes[axis_index].target;
    const float previous = target;

    // scalar 先转换并回复；越界时恢复旧值，所以数字回复不等于目标已经生效。
    context.command.scalar(&target, args);

    if (!std::isfinite(target) || std::fabs(target) > detail::target_limit(context.config)) {
        target = previous;
        std::printf("M%u target rejected: nonfinite or outside configured limit\n", axis_index);
    }
}

void on_target(char *args)
{
    set_target(0, args); // T：M0。
}

void on_target1(char *args)
{
    set_target(1, args); // U：M1，仅在双轴时注册。
}

void on_status(char *)
{
    const auto& context = runtime();

    // applied 是最近交给 move 的值；直接位置映射后它已变成 Uq 或 Iq。
    const char *applied = "applied";
    if (context.config.target_mapping == TargetMapping::position_to_voltage) {
        applied = "applied_Uq";
    } else if (context.config.target_mapping == TargetMapping::position_to_current) {
        applied = "applied_Iq";
    }

    for (unsigned axis_index = 0; axis_index < context.config.axes; ++axis_index) {
        const auto& axis = context.axes[axis_index];
        const auto& motor = *axis.motor;
        std::printf("M%u target=%.6f %s %s=%.6f angle=%.6f rad speed=%.6f rad/s gate=%d\n",
                    axis_index,
                    static_cast<double>(axis.target),
                    detail::target_unit(context.config),
                    applied,
                    static_cast<double>(motor.target),
                    static_cast<double>(motor.shaft_angle),
                    static_cast<double>(motor.shaft_velocity),
                    bsp_motor_gate_is_enabled());

        // 读取最近的电流设定与测量字段；R 不额外采样 ADC。
        if (axis.current) {
            std::printf("Iq_set=%.6f A Iq=%.6f A Id=%.6f A Uq=%.6f V\n",
                        static_cast<double>(motor.current_sp),
                        static_cast<double>(motor.current.q),
                        static_cast<double>(motor.current.d),
                        static_cast<double>(motor.voltage.q));
        }
    }
}

bool init_axis(unsigned axis_index,
               const bsp_axis_config_t& pins,
               const idf::CurrentSenseSettings& sense_settings)
{
    auto& context = runtime();
    auto& axis = context.axes[axis_index];

    // 1. 按需初始化编码器。总线由原生 AS5600 拥有，不重复调用 BSP I2C。
    if (context.config.motion != MotionControlType::velocity_openloop) {
        axis.sensor.emplace(static_cast<i2c_port_t>(pins.i2c_port),
                            static_cast<gpio_num_t>(pins.scl),
                            static_cast<gpio_num_t>(pins.sda));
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

// 前置条件：所有轴已经完成 init_axis，motor 和 driver 都有效。
// 初始化中途失败时共享电源尚未开启，不调用此函数访问未构造的轴。
// 校准失败/开环超时时先关共享电源，再停 PWM，最后由调用者打印日志。
void stop_motors()
{
    auto& context = runtime();
    bsp_motor_gate_disable();
    for (unsigned axis_index = 0; axis_index < context.config.axes; ++axis_index) {
        context.axes[axis_index].motor->disable();
    }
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
                std::printf("M%u calibration failed; shared gate disabled\n", axis_index);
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

void run(const ExampleConfig& requested)
{
    static_assert(CONFIG_FREERTOS_HZ == 1000, "Set FreeRTOS tick rate to 1000 Hz");

    // 阶段一：建立关闭状态、检查配置。入口只允许每次上电调用一次。
    auto& context = runtime();
    if (context.run_called) {
        std::puts("FOC example already initialized; reset to run again");
        return;
    }
    context.run_called = true;
    if (bsp_motor_gate_init() != ESP_OK) {
        return;
    }

    Serial.begin(115200);
    uart_vfs_dev_use_driver(0);

    if (!detail::valid_config(requested)) {
        std::puts("invalid FOC example configuration");
        return;
    }
    context.config = requested;
    const auto& config = context.config;
    context.command.decimal_places = 6;

    const auto& board = *bsp_board_get_config();
    const auto sense_settings = idf::current_sense_settings(board);
    if (CONFIG_FOC_OUTPUT_MV > CONFIG_FOC_BUS_MV / 2 ||
        CONFIG_FOC_ALIGN_MV > CONFIG_FOC_OUTPUT_MV ||
        (config.torque == TorqueControlType::foc_current && !sense_settings.valid())) {
        std::puts("invalid current-sense or voltage configuration");
        return;
    }
    std::printf("%s: automatic startup; calibration may move the rotors\n", config.name);

    // 阶段二：关使能时初始化所有轴，再统一上电并逐轴校准。
    for (unsigned axis_index = 0; axis_index < config.axes; ++axis_index) {
        if (!init_axis(axis_index, board.axes[axis_index], sense_settings)) {
            return;
        }
    }
    if (!calibrate()) {
        return;
    }

    // 阶段三：注册原生命令。回调只在后面的 command.run 中执行。
    context.command.add('T', on_target, "M0 target; R shows units and measurements");
    if (config.axes == 2) {
        context.command.add('U', on_target1, "M1 target");
    }
    context.command.add('R', on_status, "targets and measurements");
    std::printf("ready: T<value>%s | R | ?; unit=%s; echo on; use LF endings\n",
                config.axes == 2 ? " | U<value>" : "",
                detail::target_unit(config));

    // 阶段四：单任务控制循环。开环计时从启动完成开始，目标为零也计时。
    const int64_t started_us = esp_timer_get_time();
    while (true) {
        if (config.motion == MotionControlType::velocity_openloop &&
            esp_timer_get_time() - started_us > CONFIG_FOC_OPENLOOP_TIMEOUT_MS * 1000LL) {
            stop_motors();
            std::puts("open-loop time limit reached; reset to run again");
            return;
        }

        for (unsigned axis_index = 0; axis_index < config.axes; ++axis_index) {
            auto& axis = context.axes[axis_index];
            auto& motor = *axis.motor;

            // 原生 2.4 在 loopFOC 中更新相电压；开环同样需要此调用。
            // 电流模式还会在此读取 ADC、计算 Id/Iq，再运行 PI。
            motor.loopFOC();

            float target = axis.target;
            if (config.target_mapping != TargetMapping::direct) {
                // 输入是绝对位置 rad；用位置误差直接产生限幅电压/电流。
                // 这条路径不走原生 angle 模式的位置—速度级联。
                motor.shaft_angle = motor.shaftAngle();
                const float bound = config.target_mapping == TargetMapping::position_to_voltage
                                        ? motor.voltage_limit
                                        : motor.current_limit;
                target =
                    std::clamp((target - motor.shaft_angle) * CONFIG_FOC_POSITION_P_MILLI / 1000.0f,
                               -bound,
                               bound);
            }

            motor.move(target);
        }

        // 命令在本轮末更新输入目标；下一轮 move 写入设定，后续 loopFOC 消费。
        context.command.run();

        // 让出 CPU 1 tick；包含 I/O 和计算后，实际循环周期不保证恰好 1 ms。
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
} // namespace foc
