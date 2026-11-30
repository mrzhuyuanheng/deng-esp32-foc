# DengFOC V4 BSP 与示例

## 组件与应用的边界

`components/` 只有 `dengfoc_v4`，这是可单独用于其他ESP-IDF工程的板级支持包。
它采用ESP-BSP的公共头文件约定，但不是官方收录的组件，也没有发布到组件仓库。
板包源码不依赖FOC算法、示例命令、PID或任务调度。

- BSP：固定接线、板级物理参数、共享电机电源使能、两路I2C总线。
- `examples/common`：命令/限幅/状态、SimpleFOC对象、AS5600设备适配、UART和控制任务。
- `examples/<name>/main/main.cpp`：明确选择本示例的模式、轴数和调制方式。
- `esp_simplefoc`：外部算法和PWM/ADC驱动组件，由各电机示例的manifest声明。

```mermaid
flowchart TD
  E[电机示例 main] --> A[examples/common 共享应用源码]
  A --> B[dengfoc_v4 BSP]
  A --> F[esp_simplefoc]
  B --> I[外部 ESP-IDF SDK]
  A --> I
  T[独立 board_info 示例] --> B
```

公共C接口入口为 `bsp/esp-bsp.h`；`bsp/config.h` 提供不依赖SDK的只读板级描述。
完整接口、接线和资源使用约定见 [BSP说明](../components/dengfoc_v4/README.md)。

## example 怎样使用公共代码

1. `examples/<name>/CMakeLists.txt` 包含根目录的 `cmake/example.cmake`。
   它通过 `EXTRA_COMPONENT_DIRS` 注册根目录components，再包含外部IDF的project.cmake。
2. `main/CMakeLists.txt` 包含 `cmake/example_main.cmake`。
   它将main.cpp和examples/common源码编入本示例的main组件，并声明BSP、SimpleFOC和SDK依赖。
3. `main/idf_component.yml` 只声明本应用的依赖；BSP自己的manifest不依赖SimpleFOC。
   `main/Kconfig.projbuild` 用rsource引入examples/common的应用参数。
4. 启动后main.cpp调用 `foc::run_example()`：先初始化BSP使能，再组装电机和控制任务。

每个示例进入目录后直接执行 `idf.py build flash monitor`。SDK在仓库外，由IDF_PATH定位；
不需要复制到SDK或修改SDK，也没有额外构建包装脚本。每个示例保留自己的sdkconfig、build和锁文件。
根目录是工程集合，不是一个固件工程；`examples/common` 也不是独立工程或公共组件。

仅使用开发板时，在其他工程中引用components/dengfoc_v4，并声明 `REQUIRES dengfoc_v4`，
即可使用BSP C接口。不需要examples/common或本仓库的cmake文件。
BSP自带的 `components/dengfoc_v4/examples/board_info` 验证这条独立构建路径。

## common内部模块

对外仅导出 `foc/app.hpp` 和 `foc/example.hpp`，各示例不需要包含SDK或内部状态机头文件。
app.cpp负责组装与调度；Console负责UART、接收任务和输出；Session管理命令与状态；
MotorControl组装SimpleFOC并执行控制；CheckedAS5600独立处理设备访问。
Session的执行接口MotorPort保留在内部，以便主机测试；内部头文件不作为公共组件API。
阅读顺序、单位和任务约定见 [common说明](../examples/common/README.md)。

## 资源所有权

- BSP首先将GPIO12和全部PWM引脚初始化为关闭状态；后续PWM波形由esp_simplefoc管理。
  BSP重复初始化不改写已运行的GPIO。板级使能只由BSP管理。
- BSP持有两个I2C控制器；示例的CheckedAS5600使用借用的总线句柄添加设备，并负责删除设备。
  总线初始化/释放由调用者串行安排，删除前必须停止事务、移除设备；失败时保留句柄。
- 电流ADC由esp_simplefoc管理，BSP只提供引脚和换算的物理默认值，避免双重初始化ADC。
- 电机参数、PID、控制限值由应用配置。采样电阻/增益默认来自BSP；Kconfig中0使用BSP值，
  正数覆盖。已有sdkconfig的非零值继续有效；日志与实际采样使用同一解析函数。

## 当前范围

当前只有DengFOC V4 / 经典ESP32。BSP可以使用ESP-IDF类型，不追求跨MCU HAL。
未来新增板包时按真实硬件提供相应组件和适配；目前不添加板型选择器或STM32接口。
BSP电机使能接口是本项目的扩展，不属于官方统一电机API。

## 调度

当前是任务上下文的 1ms 目标控制周期，UART RX 单独任务；所有 SimpleFOC 对象仅控制任务访问。
串口停止直接拉低板级公共使能，并用 epoch 丢弃停止前排队的启动命令；因此可在阻塞校准期间停机。
电机和 ADC/I2C 初始化仅在启动阶段分配对象，控制循环不动态创建对象。
status 输出 last period / max step / overrun，连续10次计算超过1ms锁存停机。
此基线没有硬件同步 ADC/PWM 电流采样、没有 ISR 电流环，不能声称20kHz闭环。
PWM是20kHz；控制更新目标是1kHz，须以实测为准。串口输出亦会引入周期扰动。

## 官方组件适配点

- 复用 `BLDCMotor`、`BLDCDriver3PWM`、`InlineCurrentSense`。
- `esp_simplefoc 1.4.2` 的 3PWM 实现以 `_PWM_FREQUENCY` 固定20kHz，本工程不设置无效的30kHz属性。
- AS5600 使用独立 IDF 新 I2C 驱动实现 `Sensor` 接口，增加事务超时、磁场状态和失败锁存。
  不把读取失败的 -1 rad 当作有效角度。此适配不是另一套 FOC 算法。
- 相电流使用官方 ADC oneshot + 校准；两相顺序采样，不是同时采样。
- 不给每个驱动对象配置 GPIO12。公共使能只由BSP管理，单轴故障也关闭全板。
- dq 电流环与课程的简化 Iq 环不同，PI参数需重新整定；角度/速度使用 rad、rad/s。
