#pragma once
#include "example.hpp"
#include "runtime_state.hpp"

namespace foc::detail {
// 一次性注册Commander命令，异步模式启动收发任务。只通过exchange访问控制数据。
bool start_command_console(const ExampleConfig& config, RuntimeExchange& exchange);
// 仅供旧同步模式在控制任务中调用。
void service_command_console();
} // namespace foc::detail
