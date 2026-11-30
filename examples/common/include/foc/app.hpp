#pragma once
#include "foc/example.hpp"

namespace foc {
/// 从 app_main 调用一次；初始化后在当前任务运行控制循环，不自动使能电机。
/// 首次 start 可能阻塞完成对齐。初始化失败时输出原因并返回，修正后需重启。
void run_example(const Example& example);
} // namespace foc
