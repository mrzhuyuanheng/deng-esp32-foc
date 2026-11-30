# Shared FOC example code

这里是11个电机示例共用的应用源码，不是BSP或独立IDF组件。
各示例只包含 `foc/app.hpp`，选择模式、轴数和调制，再调用 `run_example()`。
该入口从app_main调用一次；成功后持续运行，初始化失败则返回并等待用户修正后重启。

## 文件职责

```text
include/foc/
  app.hpp                    对外入口
  example.hpp                对外的示例配置与模式
src/
  app.cpp                    初始化顺序、命令分发和控制调度
  console.hpp / .cpp         UART、接收任务、命令队列和状态输出
  session.hpp / .cpp         命令解析、目标限幅、状态机和MotorPort接口
  control_types.hpp          内部采样类型、限值和模式判断
  motor_control.hpp / .cpp   SimpleFOC对象组装、校准、控制和采样
  as5600_sensor.hpp / .cpp   AS5600设备访问及SimpleFOC Sensor适配
  current_sense_settings.hpp 板级默认参数与menuconfig覆盖值解析
Kconfig.projbuild             电机和示例配置，由各main的Kconfig引入
```

`cmake/example_main.cmake` 将这些源文件编入各示例自己的main组件；
内部头文件只通过私有include路径使用。独立复用BSP不需要本目录。

## 建议阅读顺序

1. 从某个示例main.cpp和example.hpp确认模式及目标单位。
2. 看app.cpp，理解初始化、命令分发、控制、空闲采样、诊断输出的顺序。
3. 看session.cpp，理解ready/running/fault及目标范围检查。
4. 看motor_control.cpp：init_axis组装硬件，configure_motor配置控制器，
   start检查磁场/使能/对齐，step执行loopFOC和move。
5. 看as5600_sensor.cpp的寄存器读写、角度换算和失败处理；串口细节在console.cpp。

## 任务与所有权

- Console使用静态生命周期，接收任务只解析文本、处理紧急停止、向队列投递命令。
  它不能直接修改Session或SimpleFOC电机对象，也不支持运行中的销毁和重初始化。
- 控制任务独占Session和MotorControl。start可能阻塞对齐，因此接收任务收到stop后
  必须先调用BSP关使能，再清空旧队列并投递带新停止代数的命令。
- 命令携带入队时的停止代数，控制任务拒绝过期的控制命令，BSP还会在使能时原子复查。
- BSP拥有I2C总线，CheckedAS5600拥有设备句柄。I2C仅在任务上下文访问，单次读取有超时。
  失败时关使能并保留最后有效角度，MotorControl通过healthy状态发现失败。
- PWM和ADC由SimpleFOC驱动管理。对象只在初始化时创建，控制循环不动态分配这些对象。

## 单位与控制约定

位置为rad、速度为rad/s、相电流及Iq/Id为A，采样偏置为V。
position_current是位置—速度—电流级联；position_torque直接由位置误差生成Iq。
初始位置目标取当前位置，fault锁存后不能通过stop/start恢复。
空闲采样只刷新角度、速度和相电流，Iq/Id可能保留上次运行的值。

保持原有1ms目标控制周期、20ms使能等待、100ms空闲采样和1s诊断输出；
连续10次控制计算超过1ms会锁存故障。PID、滤波参数、对齐与启停顺序未因拆分而调整。

## 格式与验证

使用clang-format 19（CI固定19.1.7），4空格缩进、100列、展开分支、函数间空行。
中文注释说明单位、接口约定和执行原因，不逐行复述赋值。

```sh
python3 tools/format_common.py --write
python3 tools/format_common.py --check
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

上述命令从仓库根目录运行。格式脚本只扫描common的include/src；
下载依赖和build目录不会被扫描，根目录.clang-format-ignore也排除了这些路径。
需要安装格式工具时使用 `python3 -m pip install clang-format==19.1.7`。
