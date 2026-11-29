# 来源与版权

本项目新代码用于跨平台 FOC 学习和板级适配。课程功能、硬件接线参考 DengFOC V4 和
arduino2_0_10 第五至十一章；没有复制课程 FOC/PID 实现。课程原资料及版权标识保持原样。

- [DengFOC](https://github.com/ToanTech/DengFOC_Lib)：功能及硬件参考，原课程标注 GNU GPL。
- [SimpleFOC](https://github.com/simplefoc/Arduino-FOC)：算法来源；本地选取
  espressif/arduino-foc 2.4.0~1 的可移植子集并适配，MIT 许可见 `third_party/simplefoc/LICENSE`。
  原始文件哈希、包哈希与修改记录见同目录的 `upstream.json`、`UPSTREAM.md`。
- [Ctrl-FOC-Lite](https://github.com/peng-zhihui/Ctrl-FOC-Lite)：参考 Ctrl/Platform 分层思路，未复制代码。
- esp_simplefoc 1.4.2 用于旧版工程探索；当前工程已移除组件依赖，其旧验证仅保留为历史记录。
- docs/hardware：用户提供的灯哥资料，保留原文。
- docs/datasheets：原厂或明确标注的经销商镜像，保留原 PDF 和来源信息，版权归对应厂商。

仓库的新代码尚未选择整体开源许可证；上传 GitHub 不自动授予第三方使用许可。
第三方代码保留原许可证，文档保留原版权。
