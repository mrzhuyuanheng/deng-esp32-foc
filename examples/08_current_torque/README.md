# 08_current_torque

dq 电流闭环，目标为 Iq。来源功能：第八章。

- 轴数：1；模式：`torque_current`；调制：`sine`。
- ESP-IDF：从仓库根目录运行 `python tools/build.py 08_current_torque build`。
- STM32：`foc_create(4, &settings, &callbacks)`，调用方式见平台说明。
- `example.hpp` 只选择共享配置，不依赖芯片 SDK。

上电不自动使能。目标与调试顺序见 [首次上板说明](../../docs/bringup.md)。
