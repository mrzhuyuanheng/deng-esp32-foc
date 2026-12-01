# 08 电流力矩控制：源码、ADC 与电压参数讨论记录

整理日期：2026-12-01。

> 版本说明：以下main.cpp行号、展开代码和HTML对应提交9a701ba的139行版本。
> 当前入口已改成配置与调用；实际初始化、Commander和采样循环位于
> [common/example.cpp](../common/example.cpp)，配置结构位于[example.hpp](../common/example.hpp)。
> ADC引脚传递和原生组件原理仍适用，请按函数名定位现行实现。

本文整理最近四次讨论：

1. `main.cpp` 逐行说明，以及电流采样和 ADC 引脚传递。
2. `InlineCurrentSense` 类的定义位置与职责。
3. `CONFIG_FOC_OUTPUT_MV`、`CONFIG_FOC_ALIGN_MV` 的用途。
4. 当前工程允许的最大输出电压配置。

完整的 139 行逐行说明、引脚流程图和调用链已一并保存为
[08 源码逐行讲解 HTML](foc08-line-by-line.html)。本文补充便于检索的讨论记录。
HTML 对应整理时的源码快照；后续修改代码后，行号和配置值可能变化。

## 1. main.cpp 与电流采样链路

### 1.1 本示例控制什么

[main/main.cpp](main/main.cpp) 选择：

```cpp
motor.controller = MotionControlType::torque;
motor.torque_controller = TorqueControlType::foc_current;
```

前者表示外层直接使用力矩目标，不运行速度环或位置环；后者选择 dq 电流控制。
因此 `T0.005` 表示目标 Iq 为 **0.005 A，即 5 mA**，不是 0.005 V 或 0.005 Nm。

控制关系为：

```text
目标 Iq → 与实测 Iq 比较 → 电流 PI → Uq → 三相 PWM → 电机
                    ↑                           ↓
                    └──── ADC 相电流 + 转子角度 ──┘
```

AS5600 测量转子角度；电流模块与 ADC 测量相电流，两者职责不同。

### 1.2 main.cpp 的执行阶段

| 行号 | 内容 | 关键含义 |
|---|---|---|
| 1–9 | 头文件 | 引入配置、原生组件、BSP、UART 和 FreeRTOS 接口 |
| 12–23 | 全局对象 | 创建电机、PWM、AS5600、电流采样对象和 Commander；构造不等于开始运行 |
| 25–33 | T 回调 | 原生 scalar 修改/查询目标，再检查有限值与电流限幅 |
| 35–47 | R 回调 | 打印保存的目标和反馈字段，不主动重新采 ADC |
| 49–70 | 入口与编码器 | 先关闭共享使能，初始化串口和 AS5600，检查启动时能否读角度 |
| 71–90 | 驱动与控制配置 | 配置 PWM、电流力矩模式、电压/电流限值和 PI/滤波参数 |
| 91–111 | 电流采样初始化 | 配 ADC、测零点、检查偏置并关联电流采样对象 |
| 112–129 | 电机初始化与校准 | 初始化电机后开启共享电源，等待 20 ms，再执行阻塞校准 |
| 130–139 | 命令与主循环 | 注册 T/R，然后持续采样、控制并处理串口 |

各行的详细解释见 [逐行讲解页](foc08-line-by-line.html)，包含参数续行、花括号和空行说明。

### 1.3 ADC 引脚在哪里指定

板级定义位于 [bsp/config.h](../../components/dengfoc_v4/include/bsp/config.h)：

```cpp
#define BSP_M0_CURRENT_A 39
#define BSP_M0_CURRENT_B 36
```

main.cpp 第 18–21 行把它们作为普通整数传入构造函数：

```cpp
InlineCurrentSense current_sense(
    sense_settings.shunt_ohms,
    sense_settings.gain,
    BSP_M0_CURRENT_A,
    BSP_M0_CURRENT_B
);
```

当前电阻/增益配置相当于：

```cpp
InlineCurrentSense current_sense(0.010f, 50.0f, 39, 36);
```

| 参数 | 含义 |
|---|---|
| `0.010f` | 分流电阻，单位 Ω，即 10 mΩ |
| `50.0f` | 放大器电压增益，单位 V/V |
| `39` | 第一相电流模拟输入 GPIO |
| `36` | 第二相电流模拟输入 GPIO |
| 省略的第五个参数 | 第三相输入使用默认 `NOT_SET` |

在经典 ESP32 上，GPIO39 对应 ADC1_CH3，GPIO36 对应 ADC1_CH0。
GPIO32/33/25 则是 PWM 输出引脚，不是这两路电流采样输入。

构造函数把引脚保存到 `pinA/pinB`。调用 `current_sense.init()` 时才把它们传给硬件后端：

```text
InlineCurrentSense(电阻, 增益, 39, 36)
    → 保存 pinA=39、pinB=36
    → current_sense.init()
    → _configureADCInline(driver_params, pinA, pinB, pinC)
    → configure_adc_channel(...)
    → adc_oneshot_io_to_channel(GPIO, &unit, &channel)
    → adc_oneshot_config_channel(...)
```

`current_sense.linkDriver(&driver)` 关联的是驱动对象，不负责传递 ADC 引脚。
`motor.linkCurrentSense(&current_sense)` 则把电流对象关联给电机控制算法。

### 1.4 电流具体在哪里读取

首次 ADC 读取发生在 `current_sense.init()` 的零点校准中：

```text
current_sense.init()
    → 配置 ADC 与电压校准句柄
    → calibrateOffsets()
    → 顺序读取 A/B 通道约 1000 轮，每轮延时约 1 ms
    → 求平均，保存 offset_ia / offset_ib
```

此时共享驱动电源尚未开启，目的是测得零电流条件下的输出偏置。
偏置单位为 **V**，不是 A；它应由实际采样得到，不能直接假设为固定 1.65 V。

运行时，main.cpp 第 134 行间接触发 ADC：

```text
motor.loopFOC()
    → current_sense->getFOCCurrents(electrical_angle)
    → getPhaseCurrents()
    → _readADCVoltageInline(pin, params)
    → adc_oneshot_get_calibrated_result(...)
    → adc_oneshot_read(...)          // 读取 ADC 原始码
    → adc_cali_raw_to_voltage(...)   // 转为校准后的 mV
    → mV / 1000                     // 转为 V
```

硬件后端配置 `ADC_ATTEN_DB_12`、默认位宽及电压校准句柄。
实际使用 ESP-IDF 的校准转换，不是简单套用 `raw / 4095 × 3.3V`。

这是任务上下文中的 ADC oneshot 采样，A/B 顺序读取，不是同时采样、DMA 连续采样或 PWM 中心同步采样。
PWM 载波为 20 kHz 不等于电流采样也是 20 kHz。

### 1.5 从 ADC 电压到相电流、dq 电流

基本换算为：

```text
I = (V_ADC - V_offset) / (R_shunt × gain)
```

当前 `R_shunt=0.010Ω`、`gain=50`，因此：

```text
I = (V_ADC - V_offset) × 2 A/V
```

说明性例子：零点 1.650 V，读到 1.675 V，则该相电流为 `0.025 × 2 = 0.050 A`。
这不是实际测量值。

软件中的电阻/增益必须匹配实物；填写增益 50 不会改变放大器硬件本身的增益。
`initFOC()` 还会检查电流相序和极性，可能交换通道及相关零点，或者翻转增益符号。
因此构造时的物理输入顺序与校准后的逻辑相名应区分。

两相测量通过 Clarke/Park 变换得到 dq 电流：

```text
Iα = Ia
Iβ = (Ia + 2Ib) / √3

Id = Iα cosθ + Iβ sinθ
Iq = Iβ cosθ - Iα sinθ
```

θ 是根据机械角度、极对数、方向和电角度零点计算的电角度。
**Iq 不是某一路 ADC 引脚直接读出的电流。**
本例 Id 目标默认 0；q/d PI 根据电流误差计算 Uq/Ud，再生成三相 PWM。

### 1.6 主循环顺序与状态字段

```cpp
motor.loopFOC();
motor.move(target_value);
command.run();
vTaskDelay(pdMS_TO_TICKS(1));
```

| 循环 | 目标变化的传播 |
|---|---|
| n | command.run 收到新 T 命令，修改 target_value |
| n+1 | loopFOC 仍使用旧 current_sp；随后 move 更新 motor.target/current_sp |
| n+2 | loopFOC 用新 current_sp 计算 PI 和 PWM |

`target` 是应用层目标，`applied` 是最近交给 move 的值，`Iq_set` 是电流设定值，
`Iq/Id` 是滤波后的测量值，`Uq` 是控制器输出电压指令。
`applied` 变化不代表实际电流已经跟上；R 本身也不会触发新的 ADC 读取。

1 tick 延时不代表严格 1 ms 控制周期，I2C、ADC、输出和调度都占时间。
若某相电流为 5 mA 或 1 mA，其采样信号相对零点仅变化 2.5 mV 或 0.5 mV；
Iq 不固定等于单相电流，这个例子只说明测量尺度，不能据此断定电机不动的原因。

当前硬件后端在 ADC 读取失败时返回 0.0 V，后续仍可能扣除零点并得到异常电流，
没有把独立 ADC 错误码传回 main；这是当前原生接口的限制。

## 2. InlineCurrentSense 类在哪里

类定义：[InlineCurrentSense.h，第 16 行](managed_components/espressif__arduino-foc/src/current_sense/InlineCurrentSense.h)。

```cpp
class InlineCurrentSense : public CurrentSense {
public:
    InlineCurrentSense(float shunt_resistor, float gain,
                       int pinA, int pinB, int pinC = NOT_SET);
    int init() override;
    PhaseCurrent_s getPhaseCurrents() override;
};
```

实现与关联文件：

| 文件 | 职责 |
|---|---|
| [InlineCurrentSense.cpp](managed_components/espressif__arduino-foc/src/current_sense/InlineCurrentSense.cpp) | 保存引脚和换算参数、初始化、测零点、获取相电流；入口分别在第 9、39、61、82 行 |
| [CurrentSense.h](managed_components/espressif__arduino-foc/src/common/base_classes/CurrentSense.h) | 电流采样基类接口 |
| [CurrentSense.cpp](managed_components/espressif__arduino-foc/src/common/base_classes/CurrentSense.cpp) | Clarke/Park 变换以及采样相序对齐 |
| [esp_hal_current_sense.cpp](managed_components/espressif__esp_simplefoc/port/esp/esp_hal_current_sense.cpp) | ESP32 ADC 配置、读取与电压转换 |
| [FOCMotor.cpp](managed_components/espressif__arduino-foc/src/common/base_classes/FOCMotor.cpp) | loopFOC 内调用电流采样、PI、相电压输出 |

核心类来自 `arduino-foc`，ESP32 硬件适配来自 `esp_simplefoc`；两者以组件方式一起编译，
并不要求使用 Arduino IDE。上述 managed_components 链接在本例依赖下载后可用，目录不提交到 Git。

## 3. OUTPUT_MV 与 ALIGN_MV 的区别

| 配置 | 单位 | 用途 | 原生字段 |
|---|---|---|---|
| `CONFIG_FOC_OUTPUT_MV` | mV | 正常运行的控制电压限值 | `motor.voltage_limit` |
| `CONFIG_FOC_ALIGN_MV` | mV | 启动校准时施加的对齐电压 | `motor.voltage_sensor_align` |

```cpp
motor.voltage_limit = CONFIG_FOC_OUTPUT_MV / 1000.0f;
motor.voltage_sensor_align = CONFIG_FOC_ALIGN_MV / 1000.0f;
```

### OUTPUT_MV：约束控制器能使用的电压

在电流模式下，PI 根据目标 Iq 和实测 Iq 计算 Uq，电压限值约束控制输出。
设置过小，可能出现电压输出已经到上限、实际电流仍无法达到目标；转速较高时反电动势也会影响裕量。
提高上限只是允许使用更大电压，并不代表始终输出该电压。

它不是把 12 V 母线变成了 1 V，也不是一个固定电流值。
电流目标限值由 `CONFIG_FOC_CURRENT_MA` 配置；这些控制限值不等同于硬件过流保护。
`driver.voltage_limit` 是驱动层的相电压范围，与 `motor.voltage_limit` 不应混为一谈。

### ALIGN_MV：决定校准测试电压

`motor.initFOC()` 使用对齐电压检查编码器方向、电角度零点，以及电流采样相序/极性。
电压太小可能使转子不能克服摩擦，或测试电流不足，导致校准失败；太大则可能使校准动作、电流与发热增大。

即使用户目标为 0，校准仍可能移动电机，因为此时执行的是测试电压流程，
不是按用户零电流目标运行。不能假定电流目标限值约束了校准阶段的全部行为。

## 4. OUTPUT_MV 最大可以设置多少

当前 [Kconfig.projbuild](../common/Kconfig.projbuild) 的范围为：

```text
FOC_OUTPUT_MV：100～6000 mV
FOC_ALIGN_MV：100～3000 mV
FOC_BUS_MV：12000～24000 mV
```

main.cpp 还检查：

```text
ALIGN_MV ≤ OUTPUT_MV ≤ BUS_MV / 2
```

因此当前输出配置上限为：

```text
min(6 V, 母线电压 ÷ 2)
```

12 V 母线时最高 6 V；换成 24 V 母线后，Kconfig 仍限制为 6 V。
母线一半是本项目的保守约束，并非所有 FOC 实现都必须使用的统一规则。
配置允许的最大值不代表任意电机都适合使用它，仍取决于电机、负载、电流环参数和实测表现。

## 5. 整理时实际生效的配置

以下根据本地 sdkconfig 和最近构建生成的 sdkconfig.h 核对，属于 **2026-12-01 的配置快照**：

| 项目 | 实际生效 | 08 的 sdkconfig.defaults |
|---|---|---|
| 母线电压 | 12 V | 12 V |
| 输出限压 | 1 V | 3 V |
| 对齐电压 | 1 V | 3 V |
| q/d 电流 P | 0.5 V/A | 5 V/A |
| q/d 电流 I | 10 V/(A·s) | 200 V/(A·s) |
| 电流目标限值 | 0.3 A | 0.3 A |
| M0 极对数 | 7 | 7 |
| 分流电阻、增益 | BSP 默认 10 mΩ、50 V/V | 覆盖项为 0 时采用 BSP |

已有 sdkconfig 优先，修改 sdkconfig.defaults 不会自动覆盖它。
本次只整理文档和复制讲解页，没有调整固件参数。
