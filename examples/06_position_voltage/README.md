# 06_position_voltage

位置误差直接产生 q 轴电压。来源功能：第六章两种代码组织合并为一个功能示例。

- 轴数：1；模式：`position_voltage`；调制：`sine`。
- ESP-IDF：从仓库根目录运行 `python tools/build.py 06_position_voltage build`。
- STM32：`foc_create(2, &settings, &callbacks)`，调用方式见平台说明。
- `example.hpp` 只选择共享配置，不依赖芯片 SDK。

上电不自动使能。目标与调试顺序见 [首次上板说明](../../docs/bringup.md)。
