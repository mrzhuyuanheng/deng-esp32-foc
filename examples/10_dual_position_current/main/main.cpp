#include "example.hpp"

extern "C" void app_main(void)
{
    // 双电机位置—速度—电流控制。
    foc::ExampleConfig config;
    config.name = "10_dual_position_current";
    config.axes = 2;

    config.motion = MotionControlType::angle;
    config.torque = TorqueControlType::foc_current;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
