# 11_svpwm_current

单电机 SVPWM 电流力矩。来源功能：第十一章单电机扩展。

- 轴数：1；模式：`torque_current`；调制：`space_vector`。
- ESP-IDF：从仓库根目录运行 `python tools/build.py 11_svpwm_current build`。
- STM32：`foc_create(9, &settings, &callbacks)`，调用方式见平台说明。
- `example.hpp` 只选择共享配置，不依赖芯片 SDK。

上电不自动使能。目标与调试顺序见 [首次上板说明](../../docs/bringup.md)。
