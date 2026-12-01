# Configured native SimpleFOC examples

10个电机控制示例共用此处的原生初始化与循环；各main.cpp只保留配置和 `foc::run(config)`。
00_board_check保持独立的只读诊断，不链接example.cpp。

## 文件

- `example.hpp`：ExampleConfig、TargetMapping和run入口。
- `example.cpp`：原生对象生命周期、初始化、逐轴校准、Commander回调和一个控制循环。
- `example_config.cpp`：配置组合校验、目标单位/限值，以及原生电机的模式和PI参数设置。
- `example_config.hpp`：上述规则的内部接口；示例入口仍只包含example.hpp。
- `Kconfig.projbuild`：电压、电流限值、极对数、PI和开环时限。
- `current_sense_settings.hpp`：板级电阻/增益及menuconfig覆盖项解析。
- `README.md`：本说明。

本目录不是独立ESP-IDF组件，example.cpp和example_config.cpp编入每个控制示例的main组件。
没有新增串口协议、独立RX任务、队列、自定义AS5600或运行期故障状态机。

## 配置入口

08的配置示例：

```cpp
#include "example.hpp"

extern "C" void app_main(void)
{
    // dq 电流闭环，目标为 Iq。
    foc::ExampleConfig config;
    config.name = "08_current_torque";
    config.axes = 1;

    config.motion = MotionControlType::torque;
    config.torque = TorqueControlType::foc_current;
    config.modulation = FOCModulationType::SinePWM;

    config.target_mapping = foc::TargetMapping::direct;

    foc::run(config);
}
```

| 字段 | 含义 |
|---|---|
| name | 日志名称，使用字符串字面量 |
| axes | 1或2轴，按BSP轴顺序使用资源 |
| motion | 原生torque、velocity、angle、velocity_openloop |
| torque | 原生voltage或foc_current |
| modulation | 原生SinePWM或SpaceVectorPWM |
| target_mapping | direct、position_to_voltage、position_to_current |

06使用torque/voltage加position_to_voltage；09力位使用torque/foc_current加position_to_current。
角度级联使用angle和direct。开环仅允许velocity_openloop、voltage和direct。
不合法的枚举、轴数或组合在电机对象初始化/使能之前拒绝。
单位、目标限值、是否创建编码器与电流采样由这些配置决定；数值继续从CONFIG_FOC_*读取。

## 建议阅读顺序

1. 从各示例main.cpp确认控制类型、轴数和目标映射。
2. 看example.hpp中的字段注释，区分输入目标、原生运动模式和力矩控制方式。
3. 从example.cpp底部run函数顺着四个阶段阅读：检查、初始化/校准、注册命令、控制循环。
4. 需要追ADC和引脚时进入init_axis；需要看逐轴使能顺序时进入calibrate。
5. 查单位、限值和PI赋值时看example_config.cpp，这些规则不创建或使能外设。

## 执行顺序

1. run检查配置和物理参数，初始化BSP关闭状态与原生Serial。
2. init_axis按需创建原生AS5600、PWM、电机与InlineCurrentSense，关联并初始化对象。
3. calibrate统一开启共享电源，逐轴使能、校准、禁用，全部成功后共同使能。
4. 注册T（M0）、双轴的U（M1）和R；目标初始为0。
5. 循环执行loopFOC、可选位置误差换算、move、command.run和1tick延时。

run是每次上电调用一次的接口，运行中不会返回；失败或开环超时返回，重复调用需复位。
配置复制到公共上下文。std::optional提供静态原位存储，仅构造模式所需的原生对象，直到复位。
AS5600自己管理I2C，FOC路径不混用BSP总线初始化/销毁；GPIO12共享电源仍由BSP管理。

## 行为与验证

保留自动启动/零目标、T/U/R/?、原生字符回显、位置转换、逐轴校准和开环时限。
校准期间不处理串口，T0/U0不是电源关断；仍沿用原生运行期错误处理，未添加故障锁存。
主机测试执行真实main和example.cpp，用硬件/FOC替身核对控制路径；实际时序与电流需上板确认。
格式检查：`python3 tools/format_common.py --check`，覆盖所有main.cpp、此处cpp/hpp，以及新增的原生主机测试和替身。
