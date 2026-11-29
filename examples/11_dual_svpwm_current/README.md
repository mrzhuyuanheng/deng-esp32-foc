# 11_dual_svpwm_current

双电机 SVPWM 电流力矩。对应：第十一章双电机示例；原目录重复 .ino 合并。使用 M0、M1。

此处是功能对应的 ESP-IDF + esp_simplefoc 实现，不逐行复制 DengFOC 算法或沿用其 PID。
电流控制示例使用完整 dq 电流控制（Id 目标为 0），原教程部分实现只闭合 Iq。

## 构建

在已启用 ESP-IDF 5.5.2 的终端，进入仓库根目录：

```sh
python tools/build.py 11_dual_svpwm_current menuconfig
python tools/build.py 11_dual_svpwm_current build
python tools/build.py 11_dual_svpwm_current -p COM5 flash monitor
```

COM5 只是示例，替换为实际端口。board 默认 dengfoc_v4；每个 example 独立构建目录与 sdkconfig。
首先阅读 [首次上板](../../docs/bringup.md)，核对供电、极对数、限压、采样电阻和 INA240 增益。

## 串口命令

115200、8N1，每行以换行结束。目标单位：A。

```text
status
start
target 0 0.05
target 1 0.05
status
stop
```

上电不自动使能。start 会执行必要的传感器/电流相序校准，可能带动转子。
位置示例启动时以当前位置为初始目标；target 为校准后的绝对多圈角度，不是相对位移。
stop 关闭公共 GPIO12，因此同时关闭两路电机。故障锁存后需检查并复位。
开环连续运行最多 10 秒（可配置，最大 30 秒）。状态输出里的 iq/id 在未运行时没有闭环测量意义。
尚无实物运行验证；查看 [验证记录](../../docs/validation.md)。
