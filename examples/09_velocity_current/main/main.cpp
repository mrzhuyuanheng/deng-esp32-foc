#include "example.hpp"

extern "C" void app_main(void)
{
    // 速度—电流级联控制。
    foc::ExampleConfig config;
    config.name = "09_velocity_current";
    config.axes = 1;

    config.motion = MotionControlType::velocity;
    config.torque = TorqueControlType::foc_current;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
