# 10_dual_position_current

双电机位置—速度—电流控制。对应：第十章。

## 工程结构

这是独立 ESP-IDF 工程。`main/main.cpp` 直接展示原生组件对象、参数、初始化和控制循环，
使用 `esp_simplefoc` 与原生 Commander，不经过共享应用运行器。
`examples/common` 只提供共用 Kconfig 和电流参数解析；BSP 提供引脚与共享电源使能。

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

Commander使用115200、8N1、无流控，原生字符回显开启。推荐LF换行；CR也可识别，但会提示。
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

控制、Commander和输出在同一个任务中执行。校准期间不处理串口，需等待ready后再发目标。
此路径不保留旧共享应用的磁场检查、故障锁存、软件过流计数或控制耗时停机。
原生Sensor跳过负数读数，但不会自动关闭使能；T命令的宽松数字转换不能当作严格机器协议。
原生I2C等待默认50ms，不同于旧适配的5ms；已有sdkconfig不会自动采用新defaults，
可在menuconfig的Bus Options → I2C Bus Options更新等待时间，并保持backward compatibility关闭。
主机测试与构建验证不代表实际电流响应、控制周期或串口延迟已经通过实物验证。
