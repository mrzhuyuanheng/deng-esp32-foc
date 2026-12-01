#include "example.hpp"

extern "C" void app_main(void)
{
    // 速度闭环，输出 q 轴电压。
    foc::ExampleConfig config;
    config.name = "07_velocity_voltage";
    config.axes = 1;

    config.motion = MotionControlType::velocity;
    config.torque = TorqueControlType::voltage;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
