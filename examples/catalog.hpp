#pragma once
#include "foc/types.hpp"
#include <array>
namespace foc::examples {
inline constexpr std::array<Example,11> catalog {{
    {"00_board_check", Mode::diagnostics, 2, Modulation::sine},
    {"05_openloop_velocity", Mode::open_velocity, 1, Modulation::sine},
    {"06_position_voltage", Mode::position_voltage, 1, Modulation::sine},
    {"07_velocity_voltage", Mode::velocity_voltage, 1, Modulation::sine},
    {"08_current_torque", Mode::torque_current, 1, Modulation::sine},
    {"09_velocity_current", Mode::velocity_current, 1, Modulation::sine},
    {"09_position_current", Mode::position_current, 1, Modulation::sine},
    {"09_position_torque", Mode::position_torque, 1, Modulation::sine},
    {"10_dual_position_current", Mode::position_current, 2, Modulation::sine},
    {"11_svpwm_current", Mode::torque_current, 1, Modulation::space_vector},
    {"11_dual_svpwm_current", Mode::torque_current, 2, Modulation::space_vector}
}};
}
