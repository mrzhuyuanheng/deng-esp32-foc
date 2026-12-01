# Common configuration helpers

此目录只保留三个文件：

- `Kconfig.projbuild`：各示例通过rsource复用的电机、PI、限值和开环时限配置。
- `current_sense_settings.hpp`：解析BSP电阻/增益与menuconfig覆盖值，检查有限正数；0采用板级默认值。
- `README.md`：本说明。

全部11个示例使用自己的main.cpp直接组装原生SimpleFOC对象和Commander。
这里不再包含app、Console、Session、MotorControl、自定义AS5600或统一run_example入口。
电流示例将本目录加入私有include路径；本目录不是独立ESP-IDF组件或工程。
板级引脚和共享电源使能仍在components/dengfoc_v4，BSP不依赖FOC算法。

格式检查命令沿用 `python3 tools/format_common.py --check`，实际范围为全部示例main.cpp和此处头文件。
