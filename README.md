# DengFOC IDF

面向 DengFOC V4 的 ESP-IDF / esp_simplefoc 学习工程，由一个板级支持包和应用示例组成，
覆盖现有第五章至第十一章的功能。仓库包含应用和自己的组件，ESP-IDF SDK 单独安装在仓库外，
通过 `IDF_PATH` 引用，无需把工程放进 SDK 目录或修改 SDK。

当前支持 **经典 ESP32 + DengFOC V4 + AS5600 + 在线电流检测模块**。
编译基线：ESP-IDF **5.5.2**，`espressif/esp_simplefoc` **1.4.2**。
当前只支持 ESP-IDF 平台。

## 从哪里开始

1. 阅读 [板级接线](docs/boards/dengfoc_v4.md) 和 [首次上板](docs/bringup.md)。
2. 打开已激活外部 ESP-IDF 5.5.2 的终端，进入 `examples/00_board_check`。
3. 运行 `idf.py menuconfig` 核对配置，再运行 `idf.py build`。
4. 明确实际串口后，运行 `idf.py -p COM5 flash monitor`。
5. 手动转动电机检查编码器，再依次选择开环、速度、电流和双电机示例。

**全部控制例程采用原生SimpleFOC与Commander，上电自动运行/校准，初始目标为0。**
校准会转动电机，位置模式还可能继续回到零位置；00_board_check始终禁止输出。
05开环无需校准，保留默认10秒运行时限。本仓库没有自动烧录脚本。

与普通 ESP-IDF 工程一样，也可以合并编译、烧录和监视命令：

```sh
# 已激活外部 ESP-IDF；从仓库根目录进入一个示例工程
cd examples/00_board_check
idf.py menuconfig
idf.py build flash monitor
# 多串口时指定实际端口，例如：idf.py -p /dev/ttyUSB0 build flash monitor
```

每个示例默认使用自己的 `build/` 和 `sdkconfig`；退出 monitor 使用 `Ctrl+]`。
首次构建会下载声明的第三方组件到 `managed_components/`，它不是 ESP-IDF SDK，且不提交到 Git。
从仓库根目录也可运行 `idf.py -C examples/00_board_check build`。根目录是工程集合，不是固件工程。
构建统一使用 `idf.py`，不需要额外包装脚本。

## 目录

```text
components/dengfoc_v4/   可独立引用的BSP：板级描述、共享使能和双I2C总线
  include/bsp/          C/C++公共接口，入口esp-bsp.h
  examples/board_info/  只依赖BSP的独立C示例
examples/common/        配置接口、公共原生初始化/循环、Kconfig及电流参数解析
examples/<name>/        11个可独立构建的课程示例
cmake/                  示例共享构建设置
docs/datasheets/         器件手册、来源与 SHA256
docs/hardware/           用户提供的原理图、产品手册、安装图解
tests/                  无需开发板的 C++ 测试
tools/                  结构与资料完整性检查
```

- [全部示例](examples/README.md)
- [BSP独立使用](components/dengfoc_v4/README.md)
- [共用参数说明](examples/common/README.md)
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

控制示例的main.cpp只包含配置和调用，原生控制过程统一在examples/common/example.cpp阅读。
00保留独立诊断入口。T设置M0目标，双轴U设置M1，R查询，?列出命令。
