#include "example.hpp"

extern "C" void app_main(void)
{
    // 单电机 SVPWM 电流力矩。
    foc::ExampleConfig config;
    config.name = "11_svpwm_current";
    config.axes = 1;

    config.motion = MotionControlType::torque;
    config.torque = TorqueControlType::foc_current;
    config.modulation = FOCModulationType::SpaceVectorPWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
