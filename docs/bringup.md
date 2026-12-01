# 构建、配置与首次上板

## 环境与构建

使用外部ESP-IDF5.5.x，仓库基线为5.5.2，固定esp_simplefoc1.4.2。
本工程不用Arduino IDE或Arduino core，SDK不放进项目目录。
控制main.cpp只保留配置和调用，共用examples/common/example.cpp；00诊断仍独立。
激活IDF环境后，进入对应examples/<name>目录：

```sh
idf.py menuconfig
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

端口按实际修改，Windows可用COM5；Ctrl+]退出monitor。不要跨例程共享build或sdkconfig。
首次构建下载managed_components，锁文件保留在仓库。运行命令无需额外包装脚本。

## 配置与启动

在DengFOC example settings核对供电、输出限压、对齐电压和极对数。
电流采样默认10mΩ、增益50；FOC_SHUNT_MOHM/FOC_CURRENT_GAIN为0时使用BSP值，正数覆盖。
旧sdkconfig中的非零覆盖值继续有效，必须核对实物INA240型号和电阻。
PI参数以整数乘1000配置；电压速度环与电流速度环的增益单位不同，不能直接互换。

**除00外，控制示例上电自动运行；有编码器的示例会自动校准并转动电机。**
目标初始为0，位置示例可能在校准后继续转到绝对零位置。
00仅检测，始终关闭使能；05开环没有校准，默认使能后10秒退出，即使目标为0也计时。
单电机检测不应使用会自动启动的07替代00；00当前要求连接两轴传感器/电流模块。

## 原生 Commander

串口115200、8N1、无流控。回显开启，推荐LF；CR也能识别，但原生Commander会打印提示。
20字节原生输入缓冲，无退格/历史。等待ready后输入：

| 命令 | 含义 |
|---|---|
| ? | 列出已注册的原生命令 |
| T1 / T | 设置/查询M0目标；00不提供 |
| U1 / U | 设置/查询M1目标；仅双电机控制例程提供 |
| R | 查询目标和测量；00打印角度、相电流和偏置 |
| #6 | Commander回复使用6位小数 |
| @ | 原生输出模式；@0会关闭Commander回复与回显 |

速度目标为rad/s，位置为绝对多圈rad，力矩电流目标为Iq安培，不等同于Nm。
T0/U0只设置零目标，不关闭共享驱动电源。旧start/stop/target/status/help协议已删除。
校准期间不处理串口；原生scalar采用宽松数字转换，回调只补充有限值与目标范围检查。

建议依次检查00硬件、05开环、07速度、08电流，再使用位置/双轴例程。
08可用T0.005、R，等待2秒后T0.001、R，对照target/applied/Iq_set/Iq/Uq。
小电流是否带来可见运动取决于负载、摩擦和采样条件，不能单凭运动判断是否收到了命令。

## 电流与运行限制

未做相序校准时 I=(V_ADC-V_offset)/(R_shunt×gain)。10mΩ、增益50对应0.5V/A。
相电流和dq电流不能直接与电源显示的母线电流等同。00不测Iq/Id，也不做磁场强弱检查。

原生AS5600负责I2C；默认等待设为50ms，旧sdkconfig需在Bus Options中手动更新，
并保持backward compatibility关闭。这不等于旧定制驱动的5ms超时。
运行时不再提供旧共享应用的传感器故障锁存、软件过流计数及周期超时停机。
原生Sensor跳过负数角度读数，但不会自动关使能。
初始化或校准失败保持/关闭共享使能；GPIO12控制电源，不能视为独立功率桥刹车。
本工程没有硬件逐周期过流保护、PWM同步ADC或已验证的高速电流环；需按实际硬件验证。
