#include "example_config.hpp"
#include "sdkconfig.h"
#include "bsp/config.h"

namespace foc::detail {
// 先检查枚举取值，再检查组合，避免将不支持的组合带进初始化流程。
bool valid_config(const ExampleConfig& config)
{
    if (!config.name || !*config.name || config.axes < 1 || config.axes > BSP_MOTOR_AXIS_COUNT) {
        return false;
    }

    if (config.motion != MotionControlType::torque &&
        config.motion != MotionControlType::velocity && config.motion != MotionControlType::angle &&
        config.motion != MotionControlType::velocity_openloop) {
        return false;
    }
    if (config.torque != TorqueControlType::voltage &&
        config.torque != TorqueControlType::foc_current) {
        return false;
    }
    if (config.modulation != FOCModulationType::SinePWM &&
        config.modulation != FOCModulationType::SpaceVectorPWM) {
        return false;
    }

    // 06/09 力位示例由外层计算位置误差，原生电机必须使用 torque 模式。
    switch (config.target_mapping) {
    case TargetMapping::direct:
        break;
    case TargetMapping::position_to_voltage:
        if (config.motion != MotionControlType::torque ||
            config.torque != TorqueControlType::voltage) {
            return false;
        }
        break;
    case TargetMapping::position_to_current:
        if (config.motion != MotionControlType::torque ||
            config.torque != TorqueControlType::foc_current) {
            return false;
        }
        break;
    default:
        return false;
    }

    if (config.move_before_foc && (config.motion != MotionControlType::torque ||
                                   config.target_mapping != TargetMapping::direct)) {
        return false;
    }

    // 当前开环不使用编码器或电流采样，因此只支持电压控制。
    return config.motion != MotionControlType::velocity_openloop ||
           (config.torque == TorqueControlType::voltage &&
            config.target_mapping == TargetMapping::direct);
}

static bool position_target(const ExampleConfig& config)
{
    return config.motion == MotionControlType::angle ||
           config.target_mapping != TargetMapping::direct;
}

const char *target_unit(const ExampleConfig& config)
{
    if (position_target(config)) {
        return "rad";
    }
    if (config.motion != MotionControlType::torque) {
        return "rad/s";
    }
    return config.torque == TorqueControlType::foc_current ? "A" : "V";
}

float target_limit(const ExampleConfig& config)
{
    if (position_target(config)) {
        return 1000.0f; // rad，沿用已有示例的绝对多圈位置目标范围。
    }
    if (config.motion != MotionControlType::torque) {
        return CONFIG_FOC_SPEED_LIMIT;
    }
    return config.torque == TorqueControlType::foc_current ? CONFIG_FOC_CURRENT_MA / 1000.0f
                                                           : CONFIG_FOC_OUTPUT_MV / 1000.0f;
}

void configure_motor(BLDCMotor& motor, const ExampleConfig& config)
{
    motor.controller = config.motion;
    motor.torque_controller = config.torque;
    motor.foc_modulation = config.modulation;

    // menuconfig 使用 mV/mA；原生 SimpleFOC 接口使用 V/A。
    motor.voltage_limit = CONFIG_FOC_OUTPUT_MV / 1000.0f;
    motor.voltage_sensor_align = CONFIG_FOC_ALIGN_MV / 1000.0f;
    motor.current_limit = CONFIG_FOC_CURRENT_MA / 1000.0f;
    motor.velocity_limit = CONFIG_FOC_SPEED_LIMIT;

    // 速度反馈低通对级联环和力位阻尼项共用：12 位编码器的原始
    // 速度噪声会直接进入阻尼项，产生力矩抖动；10ms 与参照例程一致。
    motor.LPF_velocity.Tf = 0.01f;
    // 只有速度/位置级联模式使用速度 PI；直接位置映射不经过此速度环。
    if (config.motion == MotionControlType::velocity || config.motion == MotionControlType::angle) {
        motor.PID_velocity.P = CONFIG_FOC_VELOCITY_P_MILLI / 1000.0f;
        motor.PID_velocity.I = CONFIG_FOC_VELOCITY_I_MILLI / 1000.0f;
        motor.PID_velocity.D = 0;
    }

    if (config.motion == MotionControlType::angle) {
        motor.P_angle.P = CONFIG_FOC_POSITION_P_MILLI / 1000.0f;
    }

    // q/d 电流环分别调节 Uq/Ud：P 的单位为 V/A，I 为 V/(A·s)。
    if (config.torque == TorqueControlType::foc_current) {
        motor.PID_current_q.P = motor.PID_current_d.P = CONFIG_FOC_CURRENT_P_MILLI / 1000.0f;
        motor.PID_current_q.I = motor.PID_current_d.I = CONFIG_FOC_CURRENT_I_MILLI / 1000.0f;
        motor.PID_current_q.D = motor.PID_current_d.D = 0;
        // Tf 为测量低通滤波的时间常数（s），不是阻塞延时。
        motor.LPF_current_q.Tf = motor.LPF_current_d.Tf = 0.002f;
    }
}

} // namespace foc::detail
