# Shared FOC example code

这里是11个电机示例共用的应用源码，不是BSP或独立IDF组件。

- `include/foc/types.hpp`、`src/session.cpp`：命令、目标限幅和状态机，可在主机测试。
- `src/backend.*`：SimpleFOC对象组装、AS5600设备访问、控制模式和电流采样。
- `src/app.cpp`：UART命令队列、任务调度和状态输出。
- `src/current_sense_settings.hpp`：解析板级默认值和menuconfig显式覆盖值。
- `Kconfig.projbuild`：电机、控制和示例参数，由各main的Kconfig文件rsource引入。

各示例的 `main.cpp` 明确选择模式、轴数和调制。`cmake/example_main.cmake`
把本目录源码编入该示例自己的main组件；各main的manifest声明esp_simplefoc依赖。
控制任务先初始化BSP使能，再创建驱动。BSP拥有I2C总线，AS5600适配拥有设备句柄。
单独复用BSP的项目不依赖本目录。
