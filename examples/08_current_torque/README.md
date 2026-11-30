# 08_current_torque

dq 电流闭环，目标为 Iq。对应：第八章。使用 M0。

此处是功能对应的 ESP-IDF + esp_simplefoc 实现，不逐行复制 DengFOC 算法或沿用其 PID。
电流控制示例使用完整 dq 电流控制（Id 目标为 0），原教程部分实现只闭合 Iq。

## 构建

在已激活仓库外 ESP-IDF 5.5.2 的终端，从仓库根目录进入本示例：

```sh
cd examples/08_current_torque
idf.py menuconfig
idf.py build flash monitor
```

需要指定串口时使用 `idf.py -p COM5 build flash monitor`，COM5 替换为实际端口。
也可分开执行 `idf.py build` 和 `idf.py -p COM5 flash monitor`；退出 monitor 使用 `Ctrl+]`。
使用 dengfoc_v4 BSP；本目录生成独立的 build/ 和 sdkconfig。
首先阅读 [首次上板](../../docs/bringup.md)，核对供电、极对数、限压、采样电阻和 INA240 增益。

本示例默认按原始第八章 M0 参数配置：12 V 供电、3 V 输出上限、3 V 传感器对齐电压、
7 极对、10 mΩ 分流电阻、INA240 增益 50，电流 PI 为 P=5、I=200。若电机或供电不同，
请在 `menuconfig` 中按实物调整；对齐阶段可能带动转子。

## 串口命令

115200、8N1、无流控，接受CR、LF或CRLF结尾。目标单位：A。
在`idf.py monitor`中直接输入完整命令并回车即可；当前输入不回显，也不支持退格编辑。

```text
status
start
target 0 0.05
status
stop
```

上电不自动使能。start 会执行必要的传感器/电流相序校准，可能带动转子。
位置示例启动时以当前位置为初始目标；target 为校准后的绝对多圈角度，不是相对位移。
stop 关闭公共 GPIO12，因此同时关闭两路电机。故障锁存后需检查并复位。
开环连续运行最多 10 秒（可配置，最大 30 秒）。状态输出里的 iq/id 在未运行时没有闭环测量意义。
尚无实物运行验证；查看 [验证记录](../../docs/validation.md)。
