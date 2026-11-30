#pragma once

#include "foc/example.hpp"

namespace foc {

inline constexpr unsigned kMaxAxes = 2;

constexpr bool uses_sensor(Mode mode)
{
    return mode != Mode::open_velocity;
}

constexpr bool uses_current(Mode mode)
{
    return mode == Mode::diagnostics || mode == Mode::torque_current ||
           mode == Mode::velocity_current || mode == Mode::position_current ||
           mode == Mode::position_torque;
}

constexpr bool position_mode(Mode mode)
{
    return mode == Mode::position_voltage || mode == Mode::position_current ||
           mode == Mode::position_torque;
}

/// 串口目标的允许范围；不是驱动器额定能力或硬件保护阈值。
struct Limits
{
    float speed = 10;      ///< rad/s。
    float current = 0.3f;  ///< A。
    float position = 1000; ///< rad，校准坐标下的绝对多圈位置。
};

/// 主控制任务更新的状态快照，串口输出也在该任务读取。
struct Sample
{
    float angle = 0;    ///< rad，多圈角度；复位后不保留圈数。
    float velocity = 0; ///< rad/s。
    float iq = 0;       ///< A，q 轴电流；仅在电流环运行时更新。
    float id = 0;       ///< A，d 轴电流；空闲时可能保留上次值。
    float ia = 0;       ///< A，经过零点和相序校准的相电流。
    float ib = 0;       ///< A。
    bool sensor_ok = false;
};

/// 电流采样的两相，避免用 bool 参数猜测查询的是哪个零点。
enum class CurrentPhase
{
    a,
    b,
};

} // namespace foc
