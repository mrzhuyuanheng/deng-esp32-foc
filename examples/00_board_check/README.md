# 00_board_check

板级检测：双 AS5600 与四路相电流，始终禁止功率输出。来源功能：硬件预检。

- 轴数：2；模式：`diagnostics`；调制：`sine`。
- ESP-IDF：从仓库根目录运行 `python tools/build.py 00_board_check build`。
- STM32：`foc_create(0, &settings, &callbacks)`，调用方式见平台说明。
- `example.hpp` 只选择共享配置，不依赖芯片 SDK。

上电不自动使能。目标与调试顺序见 [首次上板说明](../../docs/bringup.md)。
