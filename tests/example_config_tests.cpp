#include "example.hpp"
#include "bsp/esp-bsp.h"
#include <cassert>
#include <cstdlib>

int main(int argc, char **argv)
{
    assert(argc == 2);
    foc::ExampleConfig config;
    config.name = "invalid-config-test";
    switch (std::atoi(argv[1])) {
    case 0:
        config.axes = 0;
        break;
    case 1:
        config.axes = 3;
        break;
    case 2:
        config.name = nullptr;
        break;
    case 3:
        config.name = "";
        break;
    case 4:
        config.motion = static_cast<MotionControlType>(99);
        break;
    case 5:
        config.torque = static_cast<TorqueControlType>(99);
        break;
    case 6:
        config.modulation = static_cast<FOCModulationType>(99);
        break;
    case 7:
        config.target_mapping = static_cast<foc::TargetMapping>(99);
        break;
    case 8:
        config.motion = MotionControlType::velocity_openloop;
        config.torque = TorqueControlType::foc_current;
        break;
    case 9:
        config.motion = MotionControlType::velocity;
        config.target_mapping = foc::TargetMapping::position_to_voltage;
        break;
    case 10:
        config.torque = TorqueControlType::foc_current;
        config.target_mapping = foc::TargetMapping::position_to_voltage;
        break;
    case 11:
        config.target_mapping = foc::TargetMapping::position_to_current;
        break;
    case 12:
        config.move_before_foc = true;
        config.motion = MotionControlType::velocity;
        break;
    case 13:
        config.move_before_foc = true;
        config.target_mapping = foc::TargetMapping::position_to_voltage;
        break;
    default:
        assert(false);
    }
    fake_delay_hook = [](unsigned) {
        assert(false && "invalid configuration must not enter a control loop");
    };
    foc::run(config);
    assert(!fake_gate && fake_motors.empty() && fake_calibrations == 0);
    assert(fake_sensor_ports.empty() && fake_current_axes.empty());
}
