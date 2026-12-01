# Configured native SimpleFOC examples

10个电机控制示例共用此处的原生初始化与循环；各main.cpp只保留配置和 `foc::run(config)`。
00_board_check保持独立的只读诊断，不链接example.cpp。

## 分层与文件

| 层 | 文件 | 职责 |
|---|---|---|
| 入口 | `example.hpp/.cpp` | 对外配置、一次性启动、UART初始化、任务创建与失败关断 |
| 控制 | `motor_runtime.hpp/.cpp` | 原生电机/编码器/ADC/PWM生命周期、校准、FOC循环与采样计时 |
| 命令 | `command_console.hpp/.cpp` | Commander命令、目标校验、回显、状态和诊断格式化 |
| 数据交换 | `runtime_state.hpp` | 目标邮箱、快照、命令耗时；封装跨核短临界区 |
| 串口传输 | `serial_console.hpp`、`async_console.hpp` | RX/TX任务与组行；有界整行回复队列与查询合并 |
| 配置规则 | `example_config.hpp/.cpp`、`current_sense_settings.hpp`、`Kconfig.projbuild` | 配置校验、目标解析/限幅、PI参数和板级采样参数 |
| 统计与调度 | `runtime_diagnostics.hpp` | 纯数值耗时统计与超期判定，不依赖传感器/串口 |
| 构建 | `sources.cmake` | 10个控制示例和主机测试共用的实现源文件清单 |

```mermaid
flowchart LR
  A[example 启动编排] --> M[motor_runtime 控制]
  A --> C[command_console 命令]
  M --> X[runtime_state 目标和快照]
  C --> X
  M --> H[SimpleFOC / BSP 外设]
  C --> S[serial_console / async_console]
```

控制层独占电机对象，不依赖串口实现；命令层只读快照、写目标，不访问外设。
跨核锁只存在于数据交换接口中，不暴露锁或共享完整Runtime。
原response_helpers.hpp已移除：严格目标解析归入example_config，周期超期判定归入runtime_diagnostics；
AS5600计时包装为motor_runtime.cpp私有实现。保留async_console与serial_console的队列/任务分工，便于独立测试。

本目录不是独立ESP-IDF组件，sources.cmake中的实现文件编入每个控制示例的main组件。
所有控制示例默认CPU1控制（优先级4）、CPU0接收（优先级3）/发送（优先级1）；单核配置都在CPU0。
00保持独立，不链接这些控制实现。沿用Commander协议及D/D0诊断，未添加运行期故障状态机。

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
    config.move_before_foc = true; // 08沿用同轮更新，其他例程默认保留后置move。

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
| async_console | 默认true；新控制项目自动启用收发分离，false仅供旧同步路径对照 |
| move_before_foc | 默认false；08为true，仅允许直接力矩模式，保持原有同轮更新行为 |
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
3. 从example.cpp的run/run_local看模块启动顺序；控制细节在motor_runtime.cpp。
4. 追ADC和引脚时看motor_runtime的init_axis；逐轴使能看calibrate；FOC顺序看run_control_loop。
5. 命令处理看command_console.cpp；跨任务数据看runtime_state.hpp；UART字节路径看serial_console.hpp。
6. 单位、限值和PI赋值看example_config，板级换算看current_sense_settings。

## 执行顺序

1. run检查配置和物理参数，初始化BSP关闭状态与原生Serial。
2. init_axis按需创建原生AS5600、PWM、电机与InlineCurrentSense，关联并初始化对象。
3. calibrate统一开启共享电源，逐轴使能、校准、禁用，全部成功后共同使能。
4. 注册T（M0）、双轴的U（M1）、R、D/D0；目标初始为0。
5. 默认控制任务按1ms调度；08先move再loopFOC，其他模式保留loopFOC、位置误差换算、move顺序。RX调用Commander.run(line)，回复在TX处理。
6. 开环超时关闭驱动并发布最终快照；收发任务保留查询，拒绝新目标，复位后才能重新运行。

run是每次上电调用一次的接口。异步模式创建控制任务后返回；同步模式进入控制循环，失败或开环超时返回。重复调用需复位。
各模块保存自己的配置与私有上下文，通过RuntimeExchange共享数值。std::optional提供静态原位存储，仅构造模式所需的原生对象，直到复位。
AS5600自己管理I2C，FOC路径不混用BSP总线初始化/销毁；GPIO12共享电源仍由BSP管理。

## 行为与验证

保留自动启动/零目标、T/U/R/?、回车后整行回显、位置转换、逐轴校准和开环时限。
校准期间不处理串口，T0/U0不是电源关断；仍沿用原生运行期错误处理，未添加故障锁存。
主机测试执行真实main和sources.cmake中的全部实现，用硬件/FOC替身核对控制路径；实际时序与电流需上板确认。
格式检查：`python3 tools/format_common.py --check`，覆盖所有main.cpp、此处cpp/hpp，以及新增的原生主机测试和替身。

## 串口约定与复用

控制示例只需配置ExampleConfig并调用run，新项目无需复制串口任务。此推广不改变其他示例的CPU频率、PI或限压；双轴1ms周期与各模式实时上限仍需实际测量。

115200、8N1、无流控，支持LF/CR/CRLF；命令最多62字节，超长或包含NUL的整行丢弃。
T/U严格检查有限数值与范围；先发布最新目标，再排队回复。连续目标可能合并，只保证控制任务使用最新值。
16项回复队列满时丢整条回复，R/D待处理查询合并；不会为等待发送而阻塞RX。
R读取控制快照，不在串口任务访问外设。D显示控制间隔、FOC应用延迟、回复丢弃/合并、接收错误和accepted/seq。
后置move模式（包括开环）在下一轮FOC后更新seq。应用延迟不包含电脑/USB传输等待。
停止发送并等控制处理后seq应等于accepted；D0清统计但不重置序号。开环超时后未应用的目标不再继续应用。

其他ESP-IDF + esp_simplefoc项目也可以只包含serial_console.hpp（同时保留async_console.hpp），不链接电机运行时：

```cpp
#include "serial_console.hpp"
#include "driver/uart_vfs.h"
static foc::SerialConsole console;

static void receive_line(void *, char *line, int64_t received_us)
{
    // 在RX中解析命令并写入业务邮箱；不可等待外设或直接printf。
    // line只在本次回调期间有效，需保存时复制内容。
    (void)line;
    (void)received_us;
    console.println("accepted"); // 非阻塞排队到TX。
}

static void send_snapshot(void *, foc::SerialConsole::Kind)
{
    // 在TX中复制业务快照后格式化/输出，不持锁打印、不访问控制外设。
}

extern "C" void app_main()
{
    Serial.begin(115200); // CPU0安装UART驱动。
    uart_vfs_dev_use_driver(0);
    if (!console.start(nullptr, receive_line, send_snapshot)) {
        // 业务方关闭驱动/输出，复位后重试。
        return;
    }
    // 启动项目自己的业务任务。
}
```

依赖espressif__esp_simplefoc、esp_driver_uart、freertos、esp_timer、vfs，使用C++17。
服务目前专用于UART0，静态对象/上下文须存活至复位；不支持运行期销毁或重复启动。
Stream写入和request仅供RX回调使用；业务任务可用post(Kind::status/diagnostics)提交合并查询，不触碰RX行缓冲。
可将Commander的com_port设为&console，并在receive_line中调用run(line)；回显由业务回调决定。
任务/队列创建失败返回false；RX启动失败时删除TX但保留队列至复位，避免跨核延迟删除时释放队列。
