# 架构和扩展

## 依赖方向

examples -> platform app -> foc_core + board + esp_simplefoc

core 定义 `MotorPort`，不包含 FreeRTOS、ESP-IDF、Arduino 或 STM32 头文件。
platform 实现电机端口及任务/通信；board 只给出连线、公共资源、采样电阻等板级事实。
电机极对数、供电、输出限值、PID 是应用配置，不硬编码成 board 属性。

```mermaid
flowchart TD
  E[独立 examples] --> P[ESP-IDF platform]
  P --> C[可移植 core / MotorPort]
  P --> B[boards / DengFOC V4]
  P --> F[官方 esp_simplefoc 算法与 PWM / ADC]
  P --> I[AS5600 I2C / FreeRTOS / UART]
  S[未来 STM32 platform] -. 实现同一接口 .-> C
```

`espressif/arduino-foc`是官方组件依赖的算法库名称，本工程不链接Arduino core，也没有setup/loop。
ESP32上的Arduino本身同样运行于FreeRTOS之上。迁到ESP-IDF的意义是明确调度、采样、驱动和资源边界，
不代表只换框架就必然提高性能。高带宽电流控制仍需同步采样、时序测量和控制参数整定。

## 添加 board

1. 建立 `boards/<name>/board.cpp`，实现 `foc::board()`。
2. 增加 `board.cmake` 声明真实芯片 target，核对 PWM、编码器总线、ADC 和使能极性。
3. `python tools/build.py <example> --board <name> build` 使用独立配置目录。
4. 若目标不是经典 ESP32，使用对应 IDF target 并检查 MCPWM 数量；本版 platform 强制 MCPWM，
   不会悄悄降级 LEDC。当前所有课程示例只承诺经典 ESP32 的编译基线。

## 添加平台

实现新的 `MotorPort` 和 `run_example()`、调度/串口及构建入口。STM32 HAL/LL 的
PWM、ADC触发、编码器、计时均应留在新 platform 内。可复用 core 与示例语义，不能把 ESP32
的引脚编号、FreeRTOS 配置或厂商组件直接带到 STM32。

## 调度

当前是任务上下文的 1ms 目标控制周期，UART RX 单独任务；所有 SimpleFOC 对象仅控制任务访问。
串口停止直接拉低板级公共使能，并用 epoch 丢弃停止前排队的启动命令；因此可在阻塞校准期间停机。
电机和 ADC/I2C 初始化仅在启动阶段分配对象，控制循环不动态创建对象。
status 输出 last period / max step / overrun，连续10次计算超过1ms锁存停机。
此基线没有硬件同步 ADC/PWM 电流采样、没有 ISR 电流环，不能声称20kHz闭环。
PWM是20kHz；控制更新目标是1kHz，须以实测为准。串口输出亦会引入周期扰动。

## 官方组件适配点

- 复用 `BLDCMotor`、`BLDCDriver3PWM`、`InlineCurrentSense`。
- `esp_simplefoc 1.4.2` 的 3PWM 实现以 `_PWM_FREQUENCY` 固定20kHz，本工程不设置无效的30kHz属性。
- AS5600 使用独立 IDF 新 I2C 驱动实现 `Sensor` 接口，增加事务超时、磁场状态和失败锁存。
  不把读取失败的 -1 rad 当作有效角度。此适配不是另一套 FOC 算法。
- 相电流使用官方 ADC oneshot + 校准；两相顺序采样，不是同时采样。
- 不给每个驱动对象配置 GPIO12。公共使能只由 Gate 管理，单轴故障也关闭全板。
- dq 电流环与课程的简化 Iq 环不同，PI参数需重新整定；角度/速度使用 rad、rad/s。
