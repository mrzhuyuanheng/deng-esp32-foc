# 构建、配置与首次上板

## 环境

使用ESP-IDF 5.5.2（仓库约束5.5.x）和组件管理器。第一次build会下载固定esp_simplefoc 1.4.2；
生成的dependencies.lock应保留，确保传递依赖一致。本项目不用Arduino IDE，不需要Arduino core。
ESP-IDF 安装在仓库外，激活其环境后进入任意 `examples/<name>` 目录，使用标准命令：

```sh
idf.py menuconfig
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
# 或一次执行：idf.py -p /dev/ttyUSB0 build flash monitor
```

替换为实际串口，Windows 可使用 COM5；退出 monitor 使用 `Ctrl+]`。
默认 target 为经典 ESP32，无需每次 set-target。每个示例使用本目录的 build/ 和 sdkconfig。
电机示例依赖BSP和examples/common，保留整个仓库目录结构，无需修改SDK。
仅使用BSP时可以独立引用components/dengfoc_v4，见该组件README。
不要跨示例复用同一个build目录。若保留了目录重构前的缓存，运行
`idf.py fullclean` 后再 `idf.py build`；这不会删除本目录的sdkconfig。

## menuconfig

DengFOC example settings 中核对：

- 实际供电，默认12000mV；输出限压默认1000mV，校准电压不超过输出限压。
- M0/M1极对数默认7（依据2208课程，仍需核对电机）。方向/零角由校准求得。
- 电流限幅默认300mA；采样电阻和增益默认取自选中 board，DengFOC V4 为10mΩ、50 V/V。
- `FOC_SHUNT_MOHM` / `FOC_CURRENT_GAIN` 为覆盖项：0 使用 board 值，正数覆盖对应参数，
  两项可以独立设置。启动日志显示生效值及来源（board / override）。
- 已有 sdkconfig 中的非零值继续作为覆盖值；要恢复板级默认值，在 menuconfig 中将对应项改为0。
- INA240A1/A2/A3/A4增益分别20/50/100/200，按实物设置。
- PID以整数x1000配置，运行时换算浮点。速度PI在电压模式输出V、电流模式输出A，
  两种模式的合适参数不相同。本项目保守初值不等于已整定参数。

## 顺序

1. 00_board_check：接两组编码器/采样模块，功率使能始终关闭；观察角度和零电流。
   只有单电机时可先用07示例（只初始化M0），保持ready状态读取status。
2. 05开环：先低限压，发送start及target 0 1，观察短时转动；10秒自动锁存停机。
3. 07速度：start进行编码器校准，再小目标速度，验证方向和停止。
4. 08电流：确认采样幅度与零点后运行，先target 0 0.05，再逐步整定。
5. 06/09位置及10/11双电机：每轴分别验证后才一起使用。

## 命令

| 命令 | 含义 |
|---|---|
| help | 显示命令 |
| status | 运行状态、目标、角度、速度、电流、采样零点及耗时 |
| start | 校准并使能本示例所有轴；diagnostics拒绝该命令 |
| target 0 1 | M0目标，单位由示例确定 |
| target 1 0.05 | M1目标，只允许双轴示例 |
| stop | 立即关闭全板公共使能，并清除排队指令 |

位置rad、速度rad/s、力矩目标Iq安培；不会把Iq直接宣称为Nm。
位置为校准坐标下的绝对多圈角度，start时目标保持当前位置，避免主动跳零。
AS5600本身只提供单圈绝对角；多圈计数由本次运行的软件维护，复位后不保留。
NaN、Infinity、越界电流/速度及不存在的轴会被拒绝。
stop可在initFOC校准阻塞期间切断公共使能；若打断校准，需复位重新初始化。

## 电流数值的含义

未进行相序/极性校准前，基本换算为 `I = (V_ADC - V_offset) / (R_shunt * gain)`。
10mΩ、50 V/V时灵敏度为0.5 V/A，即相对零点变化0.05V对应0.1A。
`status`中的offsets为本次启动测得的零电流电压，ia/ib为相电流；Iq/Id为旋转坐标系电流。
这些值不能直接与电源显示的母线电流作数值相等的比较。
电流校准可能交换通道或反转增益，最终相序以驱动PWM与电流采样的对应关系为准。

## 当前限制

没有硬件逐周期过流保护、PWM同步ADC采样、传感器延时补偿、在线总线电压监控或已验证的高速电流环。
软件相电流阈值只是补充停机条件；官方ADC接口读失败返回值的处理能力有限。
`initFOC()`对齐阶段是官方阻塞流程，不运行外层软件过流/耗时检测；停止任务和编码器失败关使能仍有效。
GPIO12控制驱动电源稳压器，关断延迟由硬件决定，不是硬件急停接口。
当前偏移区间检查只能发现明显错误，不能可靠识别未插模块。
相电流两相由ADC顺序转换；控制任务1ms仅为目标，不保证所有配置都达到。
上板前使用限流电源并观察波形/温升，具体负载与电机参数必须实测。
