# common职责拆分

用户要求优先整理examples/common的分层/解耦。保持既有控制参数、FOC/move顺序、串口协议和任务优先级，不烧录。

- example.cpp保留一次性启动、UART初始化、任务创建与失败处理。
- motor_runtime.cpp/.hpp独占电机/编码器/ADC/PWM、校准和控制循环，不依赖串口实现。
- command_console.cpp/.hpp负责Commander命令、回显和状态格式化，不访问电机对象或BSP外设。
- runtime_state.hpp承载目标邮箱、快照和短临界区；两个模块只交换数据，不共享完整Runtime。
- serial_console.hpp和async_console.hpp保留任务/字节组行与有界回复队列分工。
- parse_target归入example_config；missed_deadline归入runtime_diagnostics；AS5600计时包装归入motor_runtime，删除混合职责的response_helpers.hpp。
- 统一common源文件清单，避免每增加实现文件就维护10份构建列表。

验证：保留117项既有测试；新增邮箱接口测试与模块依赖边界检查；比较重构前后各示例主机输出；跑格式、布局检查和全部10个电机示例构建。

完成记录：
- 入口84行；控制359行；命令218行；跨核共享数据独立封装，未共享完整Runtime。
- 119项测试通过，10个示例主机输出与拆分前逐字一致，40个C++文件格式检查、结构依赖边界和资料校验通过。
- 10个电机工程完成最终ESP-IDF构建。构建产生的9份manifest_hash变动已还原，保留此前08锁文件改动。
- 审查发现并修复同步T/R、D0/D和accepted计数兼容差异；新增集成测试先复现再验证修复。复审无新增问题。
- 未烧录。日志：/tmp/foc-layer-test.log、/tmp/foc-layer-<example>-build.log。
