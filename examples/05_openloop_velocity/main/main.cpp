#include "example.hpp"

extern "C" void app_main(void)
{
    // 单电机开环速度。
    foc::ExampleConfig config;
    config.name = "05_openloop_velocity";
    config.axes = 1;

    config.motion = MotionControlType::velocity_openloop;
    config.torque = TorqueControlType::voltage;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
