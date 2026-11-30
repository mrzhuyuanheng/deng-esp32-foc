#pragma once

namespace foc {

/// 每个示例选择的控制模式；位置为 rad，速度为 rad/s，电流力矩目标为 A。
enum class Mode
{
    diagnostics,      ///< 仅检测硬件，禁止开启电机输出。
    open_velocity,    ///< 开环速度，不使用编码器。
    position_voltage, ///< 位置误差直接生成 q 轴电压。
    velocity_voltage, ///< 速度闭环，输出 q 轴电压。
    torque_current,   ///< dq 电流闭环，输入目标 Iq。
    velocity_current, ///< 速度—电流级联。
    position_current, ///< 位置—速度—电流级联。
    position_torque,  ///< 位置误差直接生成目标 Iq。
};

enum class Modulation
{
    sine,
    space_vector,
};

/// 示例入口只选择模式、轴数和调制；引脚由 BSP 提供，电机参数来自 menuconfig。
struct Example
{
    const char *name;
    Mode mode;
    unsigned axes; ///< 当前支持 1 或 2 轴，轴编号从 0 开始。
    Modulation modulation = Modulation::sine;
};

} // namespace foc
