# 05_openloop_velocity

单电机开环速度。来源功能：第五章。

- 轴数：1；模式：`open_velocity`；调制：`sine`。
- ESP-IDF：从仓库根目录运行 `python tools/build.py 05_openloop_velocity build`。
- STM32：`foc_create(1, &settings, &callbacks)`，调用方式见平台说明。
- `example.hpp` 只选择共享配置，不依赖芯片 SDK。

上电不自动使能。目标与调试顺序见 [首次上板说明](../../docs/bringup.md)。
