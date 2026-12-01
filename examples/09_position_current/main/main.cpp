#include "example.hpp"

extern "C" void app_main(void)
{
    // 位置—速度—电流级联控制。
    foc::ExampleConfig config;
    config.name = "09_position_current";
    config.axes = 1;

    config.motion = MotionControlType::angle;
    config.torque = TorqueControlType::foc_current;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
