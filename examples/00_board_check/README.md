# 00_board_check

板级检测：双 AS5600 与四路相电流，始终禁止功率输出。对应：硬件预检。

## 工程结构

这是独立 ESP-IDF 工程。`main/main.cpp` 直接展示原生组件对象、参数、初始化和控制循环，
使用 `esp_simplefoc` 与原生 Commander，不经过共享应用运行器。
`examples/common` 只提供共用 Kconfig 和电流参数解析；BSP 提供引脚与共享电源使能。

使用两个原生 AS5600 和两个 InlineCurrentSense。没有 BLDCMotor/PWM 驱动对象，
不执行 initFOC、不开启共享使能；ADC 不需要关联 PWM 驱动即可初始化。

## 构建

激活仓库外的 ESP-IDF 5.5.x 后，从仓库根目录进入示例：

```sh
cd examples/00_board_check
idf.py menuconfig
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

替换实际串口，Windows 可使用 COM5；退出 monitor 使用 `Ctrl+]`。
每个示例使用自己的 build、sdkconfig 和依赖锁文件，保留整个仓库目录结构。
在 [首次上板](../../docs/bringup.md) 核对接线、电源、极对数、采样电阻和放大器增益。

## 启动与命令

**上电仅检测，不使能电机。** 每秒自动打印状态，也可输入R即时查询。
状态包括单圈原始角度、未做相序校准的相电流与零点偏置；没有Iq/Id测量。
`readable` 只说明角度读取成功，不代表磁场强弱检查通过。

Commander使用115200、8N1、无流控，原生字符回显开启。推荐LF换行；CR也可识别，但会提示。
原生输入缓冲20字节，无退格编辑和历史；不要使用旧start/stop/target/status文本命令。
`?`列出已注册命令，原生`#6`设置回复小数位数，`@`控制输出模式。

```text
?
R
```


## 验证范围与限制

原生I2C等待默认50ms，不同于旧适配的5ms；已有sdkconfig不会自动采用新defaults，
可在menuconfig的Bus Options → I2C Bus Options更新等待时间，并保持backward compatibility关闭。
主机测试与构建验证不代表实际电流响应、控制周期或串口延迟已经通过实物验证。
