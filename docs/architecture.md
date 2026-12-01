# DengFOC V4 BSP 与原生 SimpleFOC 示例

## 工程结构

所有示例采用官方foc_velocity_control风格：main.cpp直接声明原生对象、配置参数、初始化，
在一个任务循环里调用loopFOC、move、command.run。没有共享应用运行器或独立RX任务。
05开环也调用loopFOC更新PWM（arduino-foc2.4要求）；00仅检测编码器/电流，不创建电机或PWM对象。

- `components/dengfoc_v4`：板级引脚、物理参数、共享电源使能和可独立使用的I2C API。
- `examples/<name>/main/main.cpp`：本例控制模式、校准、原生Commander回调和控制循环。
- `examples/common/Kconfig.projbuild`：共用参数定义。
- `examples/common/current_sense_settings.hpp`：电阻与增益的默认/覆盖值解析。
- `esp_simplefoc`：原生电机、PWM、AS5600、ADC、电流控制和Commander。

```mermaid
flowchart TD
  E[各示例 main.cpp] --> F[esp_simplefoc 原生组件]
  E --> B[dengfoc_v4 BSP]
  E --> C[common 参数定义与小工具]
  F --> I[外部 ESP-IDF SDK]
  B --> I
  T[BSP board_info 独立示例] --> B
```

## 构建边界

示例根CMakeLists包含cmake/example.cmake，注册BSP并加载外部IDF构建系统。
每个main/CMakeLists直接注册main.cpp；电流示例添加common私有include路径。
每个main/idf_component.yml声明固定esp_simplefoc依赖，Kconfig引用common参数。
SDK位于仓库外，示例各自拥有build、sdkconfig和dependencies.lock。
BSP独立示例不依赖SimpleFOC；BSP可单独复制复用。

## 资源与启动

AS5600对象管理各自的I2C总线；FOC示例不调用BSP的I2C初始化或销毁接口。
双轴的AS5600地址均为0x36，但分别使用I2C0/1；PWM分别使用MCPWM0/1。
ADC由原生InlineCurrentSense管理，板级默认换算参数由BSP给出。

GPIO12是两轴共用的驱动电源使能，统一由BSP管理，不传给两个PWM驱动分别控制。
上电先关共享使能，再初始化传感器/PWM/ADC与电机；开启电源并等待20ms后自动校准。
双轴逐轴校准，全部成功后才一起运行；校准失败先关闭共享使能。
00永不使能；05无需编码器/校准，保留开环总运行时限，超时后关闭使能并返回。

## 控制语义和命令

单轴T设置目标；双轴T/U分别设置M0/M1；R读取状态，?列出原生命令。
回显由Commander提供，T回调做有限值与目标范围检查，使用其原生scalar转换。
全部控制目标初始为0；位置目标是绝对rad，校准后可能继续回到零位置。
06和09_position_torque显式计算位置误差到限幅Uq/Iq，其他位置电流例程使用位置—速度—电流级联。

初始化/校准失败保持或关闭共享使能；运行时采用原生组件行为，不再提供旧应用的磁场检查、
故障锁存、软件过流计数或耗时停机。原生Sensor::update跳过负数读数，但不会自动关闭电机。
校准期间不处理串口；T0/U0只是零目标，不切断驱动电源。串口打印会影响循环耗时。
FreeRTOS tick为1000Hz，每轮延时1tick不代表严格1kHz。没有PWM同步ADC或ISR电流环。
