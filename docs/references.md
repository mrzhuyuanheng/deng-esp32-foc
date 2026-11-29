# 实现参考

- [ESP-IDF 5.5.2](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32/)
- [esp_simplefoc 1.4.2](https://components.espressif.com/components/espressif/esp_simplefoc/versions/1.4.2)：旧版实现参考，当前已无此组件依赖。
- [SimpleFOC 算法来源包](https://components.espressif.com/components/espressif/arduino-foc/versions/2.4.0~1)：当前仓库固定子集的来源。
- [SimpleFOC 文档](https://docs.simplefoc.com/)
- [STM32Cube 开发生态](https://www.st.com/en/ecosystems/stm32cube.html)：STM32 平台工具和 HAL/LL 来源。
- [Ctrl-FOC-Lite](https://github.com/peng-zhihui/Ctrl-FOC-Lite)：参考分层组织，不把STM32硬件驱动直接搬到ESP32。
- [DengFOC](https://github.com/ToanTech/DengFOC_Lib)：课程功能与V4硬件资料来源。

本地课程输入为 `D:\work\dengfoc\arduino2_0_10`，硬件输入为 `D:\work\dengfoc\v4`。
课程功能映射见 [examples](../examples/README.md)，原始PDF见 [hardware](hardware/README.md)。

推荐阅读顺序：本仓库首次上板说明 → AS5600/INA240手册 → SimpleFOC电流感测与控制器说明 →
ESP-IDF MCPWM和ADC文档。先验证传感器/相序/电流比例，再考虑把ADC和PWM同步、优化控制周期。
