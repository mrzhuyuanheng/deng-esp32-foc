#include "example.hpp"

extern "C" void app_main(void)
{
    // 双电机 SVPWM 电流力矩。
    foc::ExampleConfig config;
    config.name = "11_dual_svpwm_current";
    config.axes = 2;

    config.motion = MotionControlType::torque;
    config.torque = TorqueControlType::foc_current;
    config.modulation = FOCModulationType::SpaceVectorPWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
