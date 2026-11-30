# DengFOC IDF

面向 DengFOC V4 的 ESP-IDF / esp_simplefoc 学习工程。以 board、platform、core、examples 分层，
覆盖现有第五章至第十一章的功能，同时保留移植其他开发板、其他芯片平台的边界。

当前支持 **经典 ESP32 + DengFOC V4 + AS5600 + 在线电流检测模块**。
编译基线：ESP-IDF **5.5.2**，`espressif/esp_simplefoc` **1.4.2**。
仅 ESP-IDF 平台已实现，STM32 是后续适配方向，不宣称已经支持。

## 从哪里开始

1. 阅读 [板级接线](docs/boards/dengfoc_v4.md) 和 [首次上板](docs/bringup.md)。
2. 打开 ESP-IDF 5.5.2 终端，运行 `python tools/build.py 00_board_check menuconfig`。
3. `python tools/build.py 00_board_check build`。
4. 明确实际串口后，运行 `python tools/build.py 00_board_check -p COM5 flash monitor`。
5. 手动转动电机检查编码器，再依次选择开环、速度、电流和双电机示例。

所有示例上电保持公共使能关闭。串口 `start` 才启动校准/控制，`stop` 同时关闭两路电机。
本仓库没有自动烧录脚本，也没有上电自动转动。

## 目录

```text
components/dengfoc_v4/   可独立引用的BSP，含board_info示例
boards/                  开发板接线、资源、器件参数（不包含 ESP-IDF 头文件）
  dengfoc_v4/            首个已实现的 board
components/foc_core/     可移植命令解析、目标限幅、运行状态与电机端口接口
platforms/esp_idf/       ESP-IDF、MCPWM、AS5600、esp_simplefoc、电流采样和串口任务
examples/               可独立构建的课程示例
docs/datasheets/         器件手册、来源与 SHA256
docs/hardware/           用户提供的原理图、产品手册、安装图解
tests/                  无需开发板的 C++ 测试
tools/                  构建与结构检查工具
```

- [全部示例](examples/README.md)
- [BSP独立使用](components/dengfoc_v4/README.md)
- [架构与扩展](docs/architecture.md)
- [参数及串口命令](docs/bringup.md)
- [资料与手册](docs/datasheets/README.md)
- [验证结果与限制](docs/validation.md)
- [实现参考与阅读顺序](docs/references.md)
- [代码及资料来源](NOTICE.md)

## 本机测试

```sh
python tools/check_layout.py
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 许可

原创 DengFOC V4 BSP（含组件自带的board_info示例）采用
[Apache-2.0](components/dengfoc_v4/LICENSE)。根目录的其他示例和工具尚未指定开源许可；
第三方依赖、课程资料和手册保留各自许可，详见 [NOTICE.md](NOTICE.md)。

GitHub 上传：这是本地 Git 仓库，尚未配置 remote。先在 GitHub 创建空仓库，再按网页提示
添加 origin 并推送 main。请确认 docs 中第三方 PDF 的再分发条件；各手册版权归原作者。
