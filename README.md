# foc

跨平台 C++17 FOC 学习工程。公共控制逻辑与芯片驱动、板级接线、示例和构建系统分离。
首个 board 为 **DengFOC V4 / 经典 ESP32**，包含双 AS5600 和两组双相电流采样。
STM32 提供通用 C 接口和 CubeMX/CubeIDE 接入层，具体 STM32 板子尚未选定。

```text
core/                     通用 Engine、FOC/PID 控制、状态机及 Hardware 接口
third_party/simplefoc/    固定版本的 MIT 算法子集，来源及修改记录随库保存
boards/dengfoc_v4/        板级引脚、芯片 target、采样参数与文档
examples/                 11 个与芯片 SDK 无关的示例配置
platforms/esp_idf/         独立 ESP-IDF 工程、原生 MCPWM/I2C/ADC、FreeRTOS/UART
platforms/stm32/           C 回调桥、CubeMX/CubeIDE 接入方法
docs/datasheets/           芯片手册、来源与校验清单
docs/hardware/             V4 产品手册、原理图、2208 安装说明
tests/                    公共控制逻辑和 STM32 C ABI 主机测试
```

算法来自 SimpleFOC 的可移植子集，已移除串口监视接口和 ESP 兼容层；不依赖 Arduino core、
Arduino IDE、esp_simplefoc 组件或下载式算法依赖。ESP32 固件的外部依赖只有 **ESP-IDF 5.5.x**
及其工具链；SDK 不放入仓库。保留该子集是为了复用已有的控制、调制和对齐算法，
并不表示任何电机参数已经完成实测整定。

## ESP32 构建

在已激活 ESP-IDF 5.5.2 的终端，从仓库根目录运行：

```sh
python tools/build.py 00_board_check build
python tools/build.py 07_velocity_voltage menuconfig
python tools/build.py 07_velocity_voltage -p COM5 flash monitor
```

也可直接以 `platforms/esp_idf` 为项目目录：

```sh
idf.py -C platforms/esp_idf -B build/manual -D FOC_BOARD=dengfoc_v4 -D FOC_EXAMPLE=07_velocity_voltage build
```

使用脚本会按 platform/board/example 隔离构建与配置。ESP-IDF 项目没有移入 SDK，也不需要修改 SDK。
启动默认禁止输出；串口 115200：`help`、`status`、`start`、`stop`、`target 0 1`。
首次 `start` 可能执行电机转动对齐，先阅读[首次上板说明](docs/bringup.md)。

## STM32 与其他平台

见 [STM32 接入说明](platforms/stm32/README.md)。用 CubeMX 配置实际板子的外设，通过
`foc_stm32.h` 回调表连接同一控制核心；CubeIDE/生成的 CMake 负责固件启动、链接和下载。
本仓库没有虚构一个已适配的 STM32 型号，也不要求 STM32 使用 ESP-IDF。

其他平台实现 `foc::Hardware`，并提供自己的构建入口即可。完整依赖边界见[架构说明](docs/architecture.md)。

## 本机测试与资料

```sh
cmake -S . -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
python tools/check_layout.py
python tools/check_datasheets.py
```

[示例清单](examples/README.md) · [DengFOC V4](docs/boards/dengfoc_v4.md) ·
[验证结果与限制](docs/validation.md) · [来源和版权](NOTICE.md)
