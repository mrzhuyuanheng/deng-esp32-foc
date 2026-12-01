#pragma once

#include "esp_simplefoc.h"

namespace foc {
/// 指令目标如何交给原生 move()。06/09 力位示例直接换算位置误差，不经过速度环。
enum class TargetMapping
{
    direct,              ///< 直接传入原生目标，单位由 motion/torque 决定。
    position_to_voltage, ///< 输入位置 rad → P × 位置误差 → 限幅 Uq，单位 V。
    position_to_current  ///< 输入位置 rad → P × 位置误差 → 限幅 Iq，单位 A。
};

/// 只描述例程差异；电压、极对数、PI 和限值继续来自 menuconfig/BSP。
struct ExampleConfig
{
    const char *name = "native FOC"; ///< 日志名称，使用生命周期覆盖运行期的字符串字面量。
    bool async_console = true;       ///< 默认CPU1控制、CPU0收发分离；false仅供旧同步路径对照。
    bool move_before_foc = false;    ///< 仅直接力矩模式可启用；08沿用同轮目标更新。
    unsigned axes = 1;               ///< 使用 BSP 的前 1 或 2 轴；轴号从 0 开始。

    MotionControlType motion = MotionControlType::torque;      ///< 外层：力矩/速度/位置/开环速度。
    TorqueControlType torque = TorqueControlType::voltage;     ///< 内层：电压或 dq 电流控制。
    FOCModulationType modulation = FOCModulationType::SinePWM; ///< 三相电压的 PWM 调制方式。
    TargetMapping target_mapping = TargetMapping::direct;
};

/// 从 app_main 所在任务调用一次：检查参数、初始化、自动校准，再持续运行控制循环。
/// async_console开启时启动独立控制任务后返回；外设由控制任务独占，串口收发通过邮箱/快照交互。
/// 初始目标为 0；位置模式可能在校准后继续回零。校准期间不处理串口命令。
/// 配置按值保存，但 name 指向的字符串不会复制；原生设备保持到复位。
/// 配置/初始化失败、开环超时或重复调用时返回；重新初始化需要复位。
void run(const ExampleConfig& config);
} // namespace foc
