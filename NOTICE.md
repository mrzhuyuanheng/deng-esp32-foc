# 来源与版权说明

本仓库新代码用于重建 ESP-IDF 学习工程。课程功能、硬件接线参考灯哥开源 DengFOC V4 和
本地 arduino2_0_10 第五至十一章。没有直接复制课程的FOC/PID实现；算法由依赖组件提供。
原课程标注GNU GPL，原资料及其版权标识保留，详见原文件；不将其重新标注为本项目许可。

- DengFOC: https://github.com/ToanTech/DengFOC_Lib
- esp_simplefoc 1.4.2: https://components.espressif.com/components/espressif/esp_simplefoc/versions/1.4.2
  Apache-2.0；来源提交 da53cfaa90b63085ef21f721f7593b5e2747d448。
- SimpleFOC / espressif/arduino-foc：由组件管理器取得，遵守包内许可证。
- Ctrl-FOC-Lite: https://github.com/peng-zhihui/Ctrl-FOC-Lite
  参考Ctrl/Platform分层思路，未复制代码。
- docs/hardware：用户提供的灯哥资料，保持原文。
- docs/datasheets：原厂或明确标注的经销商镜像，保留原始PDF，版权归对应厂商。

仓库暂未选择整体开源许可证；上传GitHub并不自动赋予第三方使用权。
发布前按自己的授权意愿选择新代码许可证，并核实第三方手册的再分发范围。
