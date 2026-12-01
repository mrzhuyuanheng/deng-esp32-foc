#include "example.hpp"

extern "C" void app_main(void)
{
    // 位置误差直接产生 Iq 目标。
    foc::ExampleConfig config;
    config.name = "09_position_torque";
    config.axes = 1;

    config.motion = MotionControlType::torque;
    config.torque = TorqueControlType::foc_current;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::position_to_current;

    foc::run(config);
}
