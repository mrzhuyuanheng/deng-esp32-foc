#pragma once
#include "example.hpp"
#include "runtime_state.hpp"

namespace foc::detail {
// 仅由控制任务调用；初始化/校准失败保持或恢复关断，外设存活至复位。
bool initialize_motors(const ExampleConfig& config);
// 只在全部轴已成功初始化后调用。
void stop_motors();
Snapshot capture_motor_snapshot();
// 旧同步模式通过可选钩子处理命令；控制层不依赖具体串口实现。
void run_control_loop(RuntimeExchange& exchange, void (*service_commands)() = nullptr);
} // namespace foc::detail
