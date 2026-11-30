#include "motor_control.hpp"
#include "bsp/esp-bsp.h"
#include "sdkconfig.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <cmath>

namespace foc::idf {
namespace {
constexpr uint32_t kPowerSettleMs = 20;
constexpr float kMinimumOffsetVolts = 0.3f;
constexpr float kMaximumOffsetVolts = 3.0f;
constexpr unsigned kOvercurrentConsecutiveSamples = 5;
} // namespace

bool MotorControl::init()
{
    const auto& board = *bsp_board_get_config();
    const auto current_settings = current_sense_settings(board);
    if (example_.axes < 1 || example_.axes > BSP_MOTOR_AXIS_COUNT) {
        return false;
    }
    if (CONFIG_FOC_OUTPUT_MV > CONFIG_FOC_BUS_MV / 2 ||
        CONFIG_FOC_ALIGN_MV > CONFIG_FOC_OUTPUT_MV) {
        return false;
    }
    if (uses_current(example_.mode) && !current_settings.valid()) {
        return false;
    }

    bsp_motor_gate_disable();
    for (unsigned axis = 0; axis < example_.axes; ++axis) {
        if (!init_axis(axis, board.axes[axis], current_settings)) {
            return false;
        }
    }
    sample_idle();
    return true;
}

bool MotorControl::init_axis(unsigned axis,
                             const bsp_axis_config_t& pins,
                             const CurrentSenseSettings& current_settings)
{
    // 先创建PWM驱动并保持关闭，再初始化编码器，随后配置电机和电流采样。
    // 此顺序与原示例一致；电流零点采样在电机未使能时进行。
    auto& a = axes_[axis];
    a.driver = std::make_unique<BLDCDriver3PWM>(pins.pwm[0], pins.pwm[1], pins.pwm[2]);
    a.driver->voltage_power_supply = CONFIG_FOC_BUS_MV / 1000.0f;
    // 驱动器限制的是各相电压；q轴输出限压另由电机对象设置。
    a.driver->voltage_limit = a.driver->voltage_power_supply;
    // esp_simplefoc 1.4.2 的MCPWM固定为20 kHz，此处不设置无效的频率参数。
    if (!a.driver->init(static_cast<int>(axis))) {
        return false;
    }
    a.driver->disable();
    if (uses_sensor(example_.mode)) {
        a.sensor = std::make_unique<CheckedAS5600>();
        if (!a.sensor->begin(axis)) {
            return false;
        }
    }
    a.motor = std::make_unique<BLDCMotor>(axis == 0 ? CONFIG_FOC_POLE_PAIRS_M0
                                                    : CONFIG_FOC_POLE_PAIRS_M1);
    auto& m = *a.motor;
    m.linkDriver(a.driver.get());
    if (a.sensor) {
        m.linkSensor(a.sensor.get());
    }
    configure_motor(m);
    if (uses_current(example_.mode)) {
        a.current = std::make_unique<InlineCurrentSense>(current_settings.shunt_ohms,
                                                         current_settings.gain,
                                                         pins.current_adc[0],
                                                         pins.current_adc[1]);
        a.current->linkDriver(a.driver.get());
        if (!a.current->init()) {
            return false;
        }
        // 零电流偏置应在有效模拟范围内；这项检查不能可靠识别未插模块。
        if (a.current->offset_ia < kMinimumOffsetVolts ||
            a.current->offset_ia > kMaximumOffsetVolts ||
            a.current->offset_ib < kMinimumOffsetVolts ||
            a.current->offset_ib > kMaximumOffsetVolts) {
            return false;
        }
        m.linkCurrentSense(a.current.get());
    }
    if (!m.init()) {
        return false;
    }
    m.disable();
    return true;
}

void MotorControl::configure_motor(BLDCMotor& motor)
{
    // 配置模式与原有PI/滤波参数；本次拆分不改变任何增益、限值或时间常数。
    motor.voltage_limit = CONFIG_FOC_OUTPUT_MV / 1000.0f;
    motor.voltage_sensor_align = CONFIG_FOC_ALIGN_MV / 1000.0f;
    motor.current_limit = CONFIG_FOC_CURRENT_MA / 1000.0f;
    motor.velocity_limit = CONFIG_FOC_SPEED_LIMIT;
    motor.foc_modulation = example_.modulation == Modulation::space_vector
                               ? FOCModulationType::SpaceVectorPWM
                               : FOCModulationType::SinePWM;
    motor.torque_controller =
        uses_current(example_.mode) ? TorqueControlType::foc_current : TorqueControlType::voltage;
    switch (example_.mode) {
    case Mode::open_velocity:
        motor.controller = MotionControlType::velocity_openloop;
        break;
    case Mode::velocity_voltage:
    case Mode::velocity_current:
        motor.controller = MotionControlType::velocity;
        break;
    case Mode::position_current:
        motor.controller = MotionControlType::angle;
        break;
    default:
        motor.controller = MotionControlType::torque;
        break;
    }
    motor.PID_velocity.P = CONFIG_FOC_VELOCITY_P_MILLI / 1000.0f;
    motor.PID_velocity.I = CONFIG_FOC_VELOCITY_I_MILLI / 1000.0f;
    motor.PID_velocity.D = 0;
    motor.LPF_velocity.Tf = 0.01f;
    motor.P_angle.P = CONFIG_FOC_POSITION_P_MILLI / 1000.0f;
    motor.PID_current_q.P = motor.PID_current_d.P = CONFIG_FOC_CURRENT_P_MILLI / 1000.0f;
    motor.PID_current_q.I = motor.PID_current_d.I = CONFIG_FOC_CURRENT_I_MILLI / 1000.0f;
    motor.PID_current_q.D = motor.PID_current_d.D = 0;
    motor.LPF_current_q.Tf = motor.LPF_current_d.Tf = 0.002f;
}

bool MotorControl::start()
{
    fault_reason_ = FaultReason::none;
    fault_ia_ = fault_ib_ = 0;
    if (example_.mode == Mode::diagnostics) {
        return false;
    }
    for (unsigned i = 0; i < example_.axes; ++i) {
        if (axes_[i].sensor) {
            if (!axes_[i].sensor->verify_magnet()) {
                fault_reason_ = FaultReason::sensor_unhealthy;
                return false;
            }
            axes_[i].sensor->update();
            if (!axes_[i].sensor->healthy()) {
                fault_reason_ = FaultReason::sensor_unhealthy;
                return false;
            }
        }
    }
    if (bsp_motor_gate_enable(expected_generation_) != ESP_OK) {
        fault_reason_ = FaultReason::gate_disabled;
        return false;
    }
    // GPIO12 开启的是驱动电源，需等待其稳定；等待期间串口任务仍可立即关使能。
    vTaskDelay(pdMS_TO_TICKS(kPowerSettleMs));
    if (!bsp_motor_gate_is_enabled()) {
        fault_reason_ = FaultReason::gate_disabled;
        return false;
    }
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i];
        a.motor->enable();
        if (!a.aligned && uses_sensor(example_.mode)) {
            const bool calibration_ok = a.motor->initFOC();
            if (!calibration_ok || !a.sensor->healthy() || !bsp_motor_gate_is_enabled()) {
                fault_reason_ = !calibration_ok
                                     ? FaultReason::calibration_failed
                                     : !a.sensor->healthy() ? FaultReason::sensor_unhealthy
                                                             : FaultReason::gate_disabled;
                stop();
                return false;
            }
            a.aligned = true;
        }
        a.motor->disable();
    }
    if (!bsp_motor_gate_is_enabled()) {
        fault_reason_ = FaultReason::gate_disabled;
        return false;
    }
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i];
        a.motor->enable();
        if (a.sensor) {
            a.sensor->update();
            a.motor->shaft_angle = a.motor->shaftAngle();
        }
    }
    started_us_ = esp_timer_get_time();
    return true;
}

void MotorControl::stop()
{
    bsp_motor_gate_disable();
    for (auto& a : axes_) {
        if (a.motor) {
            a.motor->disable();
        }
    }
}

float MotorControl::initial_target(unsigned i) const
{
    return position_mode(example_.mode) ? axes_[i].motor->shaft_angle : 0;
}

bool MotorControl::refresh_sample(unsigned i)
{
    auto& a = axes_[i];
    auto& s = a.sample;
    if (a.sensor) {
        s.sensor_ok = a.sensor->healthy();
        s.angle = a.motor->shaft_angle;
        s.velocity = a.motor->shaft_velocity;
        if (!s.sensor_ok) {
            fault_reason_ = FaultReason::sensor_unhealthy;
            return false;
        }
    }
    if (a.current) {
        auto phase = a.current->getPhaseCurrents();
        s.ia = phase.a;
        s.ib = phase.b;
        s.iq = a.motor->current.q;
        s.id = a.motor->current.d;
        if (!std::isfinite(s.ia) || !std::isfinite(s.ib)) {
            fault_reason_ = FaultReason::current_nonfinite;
            return false;
        }
        // 此处是采样后的软件阈值检查，不能替代硬件逐周期过流保护。
        float trip = std::max(1.0f, 2.0f * CONFIG_FOC_CURRENT_MA / 1000.0f);
        if (std::fabs(s.ia) > trip || std::fabs(s.ib) > trip) {
            fault_ia_ = s.ia;
            fault_ib_ = s.ib;
            if (++a.overcurrent_samples >= kOvercurrentConsecutiveSamples) {
                fault_reason_ = FaultReason::overcurrent;
                return false;
            }
        } else {
            a.overcurrent_samples = 0;
        }
    }
    return true;
}

bool MotorControl::step(const float *targets)
{
    if (!bsp_motor_gate_is_enabled()) {
        fault_reason_ = FaultReason::gate_disabled;
        return false;
    }
    if (example_.mode == Mode::open_velocity &&
        esp_timer_get_time() - started_us_ > CONFIG_FOC_OPENLOOP_TIMEOUT_MS * 1000LL) {
        fault_reason_ = FaultReason::openloop_timeout;
        return false;
    }
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i];
        auto& m = *a.motor;
        m.loopFOC();
        if (a.sensor && !a.sensor->healthy()) {
            fault_reason_ = FaultReason::sensor_unhealthy;
            return false;
        }
        float target = targets[i];
        if (example_.mode == Mode::position_voltage || example_.mode == Mode::position_torque) {
            float bound =
                example_.mode == Mode::position_voltage ? m.voltage_limit : m.current_limit;
            target = std::clamp(
                (target - m.shaft_angle) * CONFIG_FOC_POSITION_P_MILLI / 1000.0f, -bound, bound);
        }
        m.move(target);
        if (!refresh_sample(i)) {
            return false;
        }
    }
    return true;
}

void MotorControl::sample_idle()
{
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i];
        if (a.sensor && a.motor) {
            a.sensor->update();
            a.motor->shaft_angle = a.sensor->getAngle();
            a.motor->shaft_velocity = a.sensor->getVelocity();
        }
        if (a.motor) {
            refresh_sample(i);
        }
    }
}

float MotorControl::phase_offset_volts(unsigned axis, CurrentPhase phase) const
{
    const auto *current = axis < kMaxAxes ? axes_[axis].current.get() : nullptr;
    if (!current) {
        return 0;
    }
    return phase == CurrentPhase::b ? current->offset_ib : current->offset_ia;
}

} // namespace foc::idf
