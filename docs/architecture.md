# DengFOC V4 BSP 与原生 SimpleFOC 示例

## 工程结构

10个控制例程的main.cpp只配置ExampleConfig并调用foc::run；原生对象初始化、校准、
Commander和单任务循环统一在common/example.cpp。00保留独立诊断入口，不链接电机执行代码。

- `components/dengfoc_v4`：引脚、板级参数、共享使能和独立I2C API。
- `examples/<name>/main/main.cpp`：模式、轴数、调制方式与目标映射。
- `examples/common/example.hpp`：原生枚举配置接口。
- `examples/common/example.cpp`：原生对象生命周期、初始化/校准、Commander与循环。
- `examples/common/example_config.cpp`：配置校验、目标单位/限值及原生参数赋值；example_config.hpp仅供内部调用。
- `examples/common/Kconfig.projbuild`：参数定义，数值仍由sdkconfig提供。
- `examples/common/current_sense_settings.hpp`：电阻/增益默认与覆盖值解析。

```mermaid
flowchart TD
  E[10个控制例程 main 配置] --> C[common example.cpp]
  C --> F[原生 SimpleFOC 与 Commander]
  C --> B[dengfoc_v4 BSP]
  D[00 独立诊断] --> F
  D --> B
  T[BSP board_info] --> B
```

## 构建边界与生命周期

各控制main/CMakeLists将main.cpp、common/example.cpp和common/example_config.cpp编入main组件，并加入common私有头路径。
00仅编译自身main.cpp。示例根CMakeLists继续加载cmake/example.cmake和独立依赖manifest。
common不是单独组件；所有工程仍各自拥有sdkconfig、build和依赖锁文件。

公共上下文保存配置副本、原生Commander和最多两轴。每轴用optional原位持有原生对象，
仅在初始化时构造所需设备，没有动态分配对象的控制循环，也没有额外串口任务。
run每次上电只允许调用一次，重复调用不重建资源。无新命令协议、传感器实现或故障状态机。
不合法轴数/枚举/目标映射组合在初始化电机之前被拒绝。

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
