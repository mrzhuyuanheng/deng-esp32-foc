#include "example.hpp"

extern "C" void app_main(void)
{
    // dq 电流闭环，目标为 Iq。
    foc::ExampleConfig config;
    config.name = "08_current_torque";
    config.axes = 1;
    config.move_before_foc = true;

    config.motion = MotionControlType::torque;
    config.torque = TorqueControlType::foc_current;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
