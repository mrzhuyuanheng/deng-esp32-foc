# 09_position_torque

位置误差直接产生 Iq 目标。来源功能：第九章力位模式。

- 轴数：1；模式：`position_torque`；调制：`sine`。
- ESP-IDF：从仓库根目录运行 `python tools/build.py 09_position_torque build`。
- STM32：`foc_create(7, &settings, &callbacks)`，调用方式见平台说明。
- `example.hpp` 只选择共享配置，不依赖芯片 SDK。

上电不自动使能。目标与调试顺序见 [首次上板说明](../../docs/bringup.md)。
