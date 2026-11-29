# 平台、板级与控制逻辑

依赖方向：平台应用选择共享 example，构造 Engine 和具体 Hardware；Engine 只调用公共接口。
算法/PID/对齐/限幅/状态机不再藏在 ESP32 backend 内。

```mermaid
flowchart TD
    E[examples 模式与轴数] --> A[平台应用/命令/调度]
    A --> C[core Engine + Session]
    C --> S[本地 SimpleFOC 算法子集]
    C --> H[公共 Hardware 接口]
    I[ESP-IDF MCPWM/I2C/ADC] -.实现.-> H
    T[STM32 Cube 回调接入] -.实现.-> H
    B[boards 板级接线与资源] --> I
    B2[后续 STM32 board] -.绑定.-> T
```

`core/include/foc/hal.hpp` 中的 Hardware 使用 SI 单位和逻辑轴编号，不包含 GPIO、HAL 句柄、
FreeRTOS 或 SDK 类型：三相占空比、单圈角度、双相 ADC 电压、微秒时钟、延时、使能及停止代数。
外设返回失败时，公共控制层锁存故障并关闭使能。平台的 gate 比较/使能必须在与 emergency_stop
相同的临界区内完成，阻止一条较早的 start 在停止之后重新使能。

Engine 含具体控制逻辑：传感器多圈跟踪、Clarke/Park、SinePWM/SVPWM、电流 PI、速度 PI、
位置控制、偏移采样、方向/电角度/电流相序对齐。复用来源见 `third_party/simplefoc/UPSTREAM.md`。
SimpleFOC 类型不暴露在公共 API。Session 负责解析目标、边界检查、状态转换和故障锁存。

初始化允许堆分配，稳定控制循环不分配。当前时钟适配是进程级单例，因此每个固件只允许一个
Engine，其中最多两个电机轴；初始化、销毁及控制调用必须串行。中断只调用平台紧急关使能接口。
STM32 不强制 RTOS，裸机循环也可以；需要可靠的微秒时钟和有界的控制调度。

## Board 与 platform

`boards/dengfoc_v4/esp_idf.cpp` 是 ESP32 板级描述，`board.cmake` 指定真实芯片 target。
增加 ESP-IDF board 时提供同样的描述、原理图依据、资源与实测记录；platform 决定如何驱动这些资源。
当前 ESP32 驱动使用 ADC1 line-fitting 和两个 MCPWM group，不能因一个新 board 文件就宣称支持
所有 ESP32 系列。需先验证芯片外设能力，必要时在 platform 内增加实现。

STM32 board 后续放在 `boards/<name>/`，实现回调并保存 CubeMX 的 `.ioc` 和接入说明。
TIM/ADC/I2C 实例、触发源、DMA、GPIO 和驱动使能由具体板级代码选择，核心不需要条件编译。
尚未选择型号时不生成猜测性的引脚或 Cube 工程。

## 调度与精度

ESP32 使用原生 MCPWM 20 kHz，任务控制周期目标 1 ms；ADC 两相顺序转换，尚未 PWM 同步。
任务间隔超过 5 ms 或连续 10 次控制执行超过 1 ms 时锁存停止。串口输出可能影响周期，状态命令应适量。
默认对齐是阻塞流程，UART stop 仍可在另一个任务切断公共使能；STM32 须从中断/独立任务提供同等停止入口。
迁移到 IDF 本身不保证控制带宽提升；Arduino-ESP32 也运行于 FreeRTOS 之上。高速电流环还需要
同步采样、角度延时处理、时序测量、参数整定及硬件保护。
