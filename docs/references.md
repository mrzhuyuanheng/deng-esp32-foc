# 实现参考

- [ESP-IDF 5.5.2](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32/)
- [esp_simplefoc 1.4.2](https://components.espressif.com/components/espressif/esp_simplefoc/versions/1.4.2)
- [官方组件源代码](https://github.com/espressif/esp-iot-solution/tree/da53cfaa90b63085ef21f721f7593b5e2747d448/components/motor/esp_simplefoc)
- [SimpleFOC 文档](https://docs.simplefoc.com/)
- [Ctrl-FOC-Lite](https://github.com/peng-zhihui/Ctrl-FOC-Lite)：参考分层组织，不把STM32硬件驱动直接搬到ESP32。
- [DengFOC](https://github.com/ToanTech/DengFOC_Lib)：课程功能与V4硬件资料来源。

本地课程输入为 `D:\work\dengfoc\arduino2_0_10`，硬件输入为 `D:\work\dengfoc\v4`。
课程功能映射见 [examples](../examples/README.md)，原始PDF见 [hardware](hardware/README.md)。

推荐阅读顺序：本仓库首次上板说明 → AS5600/INA240手册 → SimpleFOC电流感测与控制器说明 →
ESP-IDF MCPWM和ADC文档。先验证传感器/相序/电流比例，再考虑把ADC和PWM同步、优化控制周期。
