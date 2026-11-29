# STM32CubeMX / CubeIDE 接入

这是可编译的通用接入层，不绑定一个未经选择的 STM32 板子。公共 FOC 算法与 ESP32 共用；
这里没有 STM32 SDK 副本，也不依赖 ESP-IDF。实际 ARM 编译、外设接线和上板验证待选定板子后进行。

## 外设回调

`include/foc_stm32.h` 是 C 头文件，可由 CubeMX 的 `main.c` 包含。按实际板子实现：

| 回调 | 契约 |
|---|---|
| initialize | 初始化所需 PWM/编码器/采样；整个过程保持功率使能关闭 |
| pwm | 逻辑轴的三相占空比 0..1；实现预装载及同步更新；失败返回 0 |
| encoder | 弧度 [0,2π)，要求时检查磁铁状态；AS5600 I2C 错误不能当成零角度 |
| current_volts | 两路已标定 ADC 电压；尚未减偏移/换算电流；失败返回 0 |
| time_us | 64 位单调微秒时钟，处理中断/计数器溢出；HAL_GetTick 单独不够 |
| sleep_us | 控制上下文延时；校准会使用它，不得在 ISR 运行校准 |
| gate_write | ISR 安全的使能 GPIO 写入，不得阻塞或调用延时 |
| critical_enter/exit | 保存和恢复原中断屏蔽值，不能直接无条件打开中断 |

先 `foc_default_settings`，核对供电、极对数、分流电阻、放大器增益和输出限值，再 `foc_create`。
`foc_example_name/count` 查询共享 11 个示例。创建返回空指针表示配置或硬件初始化失败。
创建成功也不会自动转动。`foc_command(app,"start")` 可能阻塞数秒完成对齐；
`foc_command(app,"target 0 1")` 修改目标；`foc_tick` 应在主循环或任务中每 1 ms 调用。

`foc_emergency_stop` 是唯一可从 ISR 调用的入口，只关使能并递增停止代数；下一次控制调用同步状态。
回调临界区负责与 start 原子互斥。不要从 ISR 调用 create/destroy/command/tick，也不要多个任务同时调用。
销毁之前停用引用该 app 的中断。一个固件仅一个 app，支持双轴；create 使用 C++ 堆，预留足够 heap。
无 RTOS 的程序应在定时器 ISR 设置调度标志，由主循环执行 tick，禁止在 ISR 内做 I2C 和校准。

## CubeMX 生成 CMake 工程

保留自己的 toolchain、启动文件、链接脚本和 HAL。确保工程启用 CXX，ARM CPU/FPU/float ABI 参数
通过 toolchain 应用于**所有库**，然后在固件 target 创建后：

```cmake
include(/path/to/foc/platforms/stm32/integration.cmake)
foc_attach_stm32(${CMAKE_PROJECT_NAME})
```

不要仅给主 target 设置 `-mcpu`/`-mfloat-abi`，否则 FOC 库可能与主程序 ABI 不一致。
该 helper 链接 foc_core/foc_stm32，并使用 C++ 链接器。

## CubeIDE 托管工程

启用 C++17，链接 `libstdc++`/数学库；启动文件和链接脚本继续使用 Cube 生成版本。
以链接资源加入 `core/src`、`third_party/simplefoc/src` 中 `core/sources.cmake` 明确列出的 9 个源文件，
再加 `platforms/stm32/src/bridge.cpp`。不要导入 ESP-IDF 源文件。
include 路径：`core/include`、`third_party/simplefoc/src`、`examples`、`platforms/stm32/include`。
全体 C++ 源定义 `SIMPLEFOC_DISABLE_DEBUG`。保留工具链默认 C++ 运行库和 new/delete 支持。
Keil/IAR 可沿用相同源文件列表，但本仓库目前未验证这两种工具链。

`integration_example.c` 演示接线位置；board_* 函数声明必须由实际 board 实现，不能直接下载该模板。
优先用 PWM 触发 ADC/DMA；电压必须来自完整且一致的新采样帧。不要把失效采样值持续返回为成功。
