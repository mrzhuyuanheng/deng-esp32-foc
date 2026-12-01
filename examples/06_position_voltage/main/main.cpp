#include "example.hpp"

extern "C" void app_main(void)
{
    // 位置误差直接产生 q 轴电压。
    foc::ExampleConfig config;
    config.name = "06_position_voltage";
    config.axes = 1;

    config.motion = MotionControlType::torque;
    config.torque = TorqueControlType::voltage;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::position_to_voltage;

    foc::run(config);
}
