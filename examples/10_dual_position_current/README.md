# 10_dual_position_current

双电机位置—速度—电流控制。对应：第十章。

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
cd examples/10_dual_position_current
idf.py menuconfig
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

替换实际串口，Windows 可使用 COM5；退出 monitor 使用 `Ctrl+]`。
每个示例使用自己的 build、sdkconfig 和依赖锁文件，保留整个仓库目录结构。
在 [首次上板](../../docs/bringup.md) 核对接线、电源、极对数、采样电阻和放大器增益。

## 启动与命令

**上电自动初始化和校准，转子会移动；校准成功后初始目标为0。**
位置目标是校准坐标下的绝对多圈角度；初始0可能让电机继续转到零位置，不是保持当前位置。
两轴分配独立I2C控制器和MCPWM组；逐轴校准，任何一轴校准失败都会关闭共享使能。

串口使用115200、8N1、无流控，回车后整行回显，支持LF/CR/CRLF，最多62字节。
原生输入缓冲20字节，无退格编辑和历史；不要使用旧start/stop/target/status文本命令。
`?`列出已注册命令，原生`#6`设置回复小数位数，`@`控制输出模式。

```text
?
R
T1
T
U1
U
R
T0
U0
```

`T<value>`设置M0目标，`T`查询目标，单位为 **rad**。
`U<value>`设置M1目标，`U`查询M1目标，单位同样为 **rad**。
`R`显示目标、实际传给move的值和测量值。数字解析沿用原生scalar，回调拒绝非有限与超限目标。
该模式是原生angle控制的位置—速度—电流级联。
`Iq_set/Iq/Id/Uq`分别表示电流目标、测量q/d轴电流与q轴电压。
**T0/U0只设置零目标，不切断驱动电源，也不是急停。** 没有S1/S0状态机。

## 验证范围与限制

公共运行时默认将控制、串口接收和发送分成三个任务，查询只读快照；回复拥塞时可丢弃或合并。详见[公共串口说明](../common/README.md#串口约定与复用)。校准期间不处理串口，需等待ready后再发目标。
此路径不保留旧共享应用的磁场检查、故障锁存、软件过流计数或控制耗时停机。
原生Sensor跳过负数读数，但不会自动关闭使能；T命令的宽松数字转换不能当作严格机器协议。
原生I2C等待默认50ms，不同于旧适配的5ms；已有sdkconfig不会自动采用新defaults，
可在menuconfig的Bus Options → I2C Bus Options更新等待时间，并保持backward compatibility关闭。
主机测试与构建验证不代表实际电流响应、控制周期或串口延迟已经通过实物验证。
