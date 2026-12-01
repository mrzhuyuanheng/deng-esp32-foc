# 08_current_torque

dq 电流闭环，目标为 Iq。对应：第八章。

## 工程结构

这是独立 ESP-IDF 工程。`main/main.cpp` 直接展示原生组件对象、参数、初始化和控制循环，
使用 `esp_simplefoc` 与原生 Commander，不经过共享应用运行器。
`examples/common` 只提供共用 Kconfig 和电流参数解析；BSP 提供引脚与共享电源使能。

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

## 启动与命令

**上电自动初始化和校准，转子会移动；校准成功后初始目标为0。**

Commander使用115200、8N1、无流控，原生字符回显开启。推荐LF换行；CR也可识别，但会提示。
原生输入缓冲20字节，无退格编辑和历史；不要使用旧start/stop/target/status文本命令。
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
`R`显示目标、实际传给move的值和测量值。数字解析沿用原生scalar，回调拒绝非有限与超限目标。
`Iq_set/Iq/Id/Uq`分别表示电流目标、测量q/d轴电流与q轴电压。
**T0/U0只设置零目标，不切断驱动电源，也不是急停。** 没有S1/S0状态机。
可依次输入T0.005、R，等待2秒后输入T0.001、R，比较目标和测量电流；不能仅凭电机是否运动判断收包。

## 验证范围与限制

控制、Commander和输出在同一个任务中执行。校准期间不处理串口，需等待ready后再发目标。
此路径不保留旧共享应用的磁场检查、故障锁存、软件过流计数或控制耗时停机。
原生Sensor跳过负数读数，但不会自动关闭使能；T命令的宽松数字转换不能当作严格机器协议。
原生I2C等待默认50ms，不同于旧适配的5ms；已有sdkconfig不会自动采用新defaults，
可在menuconfig的Bus Options → I2C Bus Options更新等待时间，并保持backward compatibility关闭。
主机测试与构建验证不代表实际电流响应、控制周期或串口延迟已经通过实物验证。

## 深入阅读

- [源码、ADC采样与电压参数讨论记录](current-sense-and-voltage-notes.md)
- [main.cpp 139行逐行讲解与采样流程图（HTML）](foc08-line-by-line.html)
