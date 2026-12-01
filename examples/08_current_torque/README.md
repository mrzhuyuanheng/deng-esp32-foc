# 08_current_torque

dq 电流闭环，目标为 Iq。对应：第八章。

## 工程结构

这是独立ESP-IDF工程。`main/main.cpp`只配置原生控制类型、轴数、调制方式和目标映射，
随后调用 `foc::run(config)`。公共入口位于[common/example.cpp](../common/example.cpp)，
控制与校准位于[motor_runtime.cpp](../common/motor_runtime.cpp)，命令位于[command_console.cpp](../common/command_console.cpp)，配置接口见[example.hpp](../common/example.hpp)。
电压、极对数、PI与限值仍来自menuconfig；BSP提供引脚与共享电源使能。

使用原生 AS5600；I2C 由它管理，不再调用 BSP 的总线初始化/销毁。
相电流由原生 InlineCurrentSense 采样，dq 电流控制由 SimpleFOC 执行。

## 构建

激活仓库外的 ESP-IDF 5.5.x 后，从仓库根目录进入示例：

```sh
cd examples/08_current_torque
idf.py menuconfig
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

替换实际串口，Windows 可使用 COM5；退出 monitor 使用 `Ctrl+]`。
每个示例使用自己的 build、sdkconfig 和依赖锁文件，保留整个仓库目录结构。
在 [首次上板](../../docs/bringup.md) 核对接线、电源、极对数、采样电阻和放大器增益。

08 默认参数：12 V供电、3 V输出限压、3 V对齐电压、7极对、10 mΩ分流电阻、
增益50，电流PI为P=5、I=200。已有sdkconfig中的值优先，需按实际电机核对。
08默认CPU频率为240 MHz，为1 ms控制计算增加余量；已有sdkconfig需在menuconfig中更新CPU频率。

## 启动与命令

**上电自动初始化和校准，转子会移动；校准成功后初始目标为0。**

串口使用115200、8N1、无流控。接收任务支持LF/CR/CRLF，在回车后整行回显。
输入最多62字节，超长整行丢弃；无退格编辑和历史。不要使用旧start/stop/target/status文本命令。
`?`列出已注册命令，原生`#6`设置回复小数位数，`@`控制输出模式。

```text
?
R
T0.05
T
R
T0
```

`T<value>`设置M0目标，`T`查询目标，单位为 **A**。
`R`显示目标、实际传给move的值和测量值。目标先严格解析并检查范围，再发布给控制任务，最后排队回复；拒绝非有限值、超限值和数字后的杂字符。
`Iq_set/Iq/Id/Uq`分别表示电流目标、测量q/d轴电流与q轴电压。
**T0/U0只设置零目标，不切断驱动电源，也不是急停。** 没有S1/S0状态机。
小电流可能不足以克服静摩擦和齿槽力矩，且几mA已接近采样噪声；不能仅凭电机是否运动判断收包。
先查看R中的目标与Iq是否跟随，再判断起转门槛，不要为起转直接大幅提高目标。

## 验证范围与限制

08启用 `async_console`：CPU1运行优先级4的控制任务，CPU0运行优先级3的接收任务和优先级1的发送任务。
接收任务阻塞等待UART，完整命令到达后立即校验、发布目标，回复排入16项有界队列。
重复R/D查询会合并；队列满时丢弃整条回复并计数，不等待发送，也不撤销已经接受的目标。
电机、编码器、ADC和PWM由控制任务独占；跨核临界区只交换目标和快照。
控制任务用vTaskDelayUntil按1ms调度，落后于计划周期时跳过补跑并计数。
08的直接Iq模式在本轮loopFOC前写入目标；其他控制例程同样默认收发分离，并保留原有FOC/move调用顺序。
R由发送任务读取最新控制快照；目标邮箱保留最新值，不保证每个快速连续输入的中间值都执行。
串口仍为115200，数据显示受线路速度限制；队列饱和时可能看不到部分回显或回复，可用D核对accepted与seq。
校准期间不处理串口，需等待ready后再发目标。
此路径不保留旧共享应用的磁场检查、故障锁存、软件过流计数或控制耗时停机。
原生Sensor跳过负数读数，但不会自动关闭使能；当前诊断统计不会自动实施过流或超期停机。
原生I2C等待默认50ms，不同于旧适配的5ms；已有sdkconfig不会自动采用新defaults，
可在menuconfig的Bus Options → I2C Bus Options更新等待时间，并保持backward compatibility关闭。
主机测试与构建验证不代表实际电流响应、控制周期或串口延迟已经通过实物验证。

## 深入阅读

- [源码、ADC采样与电压参数讨论记录](current-sense-and-voltage-notes.md)
- [重构前展开版139行逐行讲解与采样流程图（历史HTML）](foc08-line-by-line.html)

当前main.cpp为带注释的配置入口。上述139行HTML保留为9a701ba版本的展开式教学快照；
当前初始化与ADC调用位置应在[motor_runtime.cpp](../common/motor_runtime.cpp)中查找init_axis与控制循环。

## 串口干扰诊断

- `D0`：请求清空运行期统计（异步模式下一控制轮生效）；等待至少一轮后再取样。
- `D`：查看控制间隔的平均/最大值、样本数、控制计算最大耗时、串口处理最大耗时，
  以及实际AS5600读取的平均/最大耗时和失败次数。单位均为微秒。
- `command max`：接收任务处理完整命令的最大耗时，不包含线路发送时间。
- `target_apply`：从接收任务拿到完整目标命令，到控制任务使用该目标完成本轮FOC的耗时。
  不包含电脑/USB传输延迟；samples只计实际应用的最新目标。
- `accepted`：已接受目标的序号；`seq`：最近应用的序号。突发输入会合并中间目标，停止发送后两者应一致。
- `missed_periods`：调度落后后重新定基准的次数，不是精确丢失周期总数。
- `tx_dropped/coalesced/rx_errors`：丢弃回复、合并查询、丢弃超长/非法输入行的次数。
- 诊断只包装原生AS5600读取计时，不增加传感器访问；不修改PI与电流目标限值。

M0、零电流目标下，以连续10次R做对照，实测结果如下（一次测试，非实时上限保证）：

| 实现 | 空闲最大控制间隔 | 连续查询最大控制间隔 | I2C读失败 |
|---|---:|---:|---:|
| 串口与控制共用任务 | 2000 us | 127000 us | 0 |
| 第一版：08独立串口任务（同核） | 1979 us | 2003 us | 0 |

独立串口任务的整批处理耗时约153 ms，但控制仍继续更新。
测试未施加非零电流，不能据此证明带载稳定性或30 mA起转门槛的原因。

双核三任务版在零目标下交错输入40次R与40次T0，实测结果如下（每行一次测试）：

| CPU频率 | 空闲平均周期 | 压力最大控制间隔 | 目标应用平均/最大延迟 | 重新定基准次数 | I2C读失败 |
|---|---:|---:|---:|---:|---:|
| 160 MHz | 1000 us | 2494 us | 1482 / 1898 us | 2 | 0 |
| 240 MHz | 1000 us | 2427 us | 1359 / 2025 us | 1 | 0 |
| 240 MHz最终固件复测 | 1000 us | 2444 us | 1394 / 1977 us | 1 | 0 |

240 MHz空闲最大计算耗时从837 us降至741 us，保留该配置以增加计算余量；
压力下仍有超期，不能据此承诺每轮都在1 ms内完成。
最终固件复测丢弃96条回复、合并37次查询，但最终seq=accepted=41，最后目标已应用。
这验证了回复拥塞时仍能接收并应用最新目标，不代表每个中间目标都执行，也不证明带载稳定性。

单纯查询复测脚本为 `uart_timing.commands`；收发混合压力脚本为 `uart_response.commands`
（40次R与40次T0交错输入，再检查机器可读模式），由ESP-IDF monitor的command-stream模式执行。
**monitor默认复位并自动校准，转子会移动；脚本随后只设置T0。** 从仓库根目录、激活IDF后：

```sh
python -m esp_idf_monitor --port /dev/ttyUSB0 --baud 115200 --eol LF \
  examples/08_current_torque/build/foc_08_current_torque.elf \
  < examples/08_current_torque/uart_timing.commands > /tmp/foc-uart-timing.log 2>&1
python3 tools/check_foc_timing.py /tmp/foc-uart-timing.log
```

检查脚本要求此板本次负载测试的最大控制间隔小于5 ms；它不是通用FOC安全阈值。
由于R会合并，检查不再要求每条R都有一份回复。对uart_response.commands的日志可增加
`--max-apply-us 3000 --expected-seq 41`，检查压力窗口最后一条目标已应用且应用延迟小于3ms。

```sh
python -m esp_idf_monitor --port /dev/ttyUSB0 --baud 115200 --eol LF \
  examples/08_current_torque/build/foc_08_current_torque.elf \
  < examples/08_current_torque/uart_response.commands > /tmp/foc-uart-response.log 2>&1
python3 tools/check_foc_timing.py /tmp/foc-uart-response.log \
  --max-apply-us 3000 --expected-seq 41
```
