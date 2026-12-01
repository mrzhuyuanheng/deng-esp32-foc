# 验证记录

日期：2026-11-29至2026-12-01。此记录区分构建验证与实物验证。

## 全部11个原生示例与common精简（2026-12-01，当前代码）

- 全部main.cpp直接使用原生SimpleFOC对象与Commander；删除common中的旧运行器、状态机、
  串口协议与AS5600适配，以及旧example_main.cmake和只针对旧协议/状态机的测试。
  common从17文件减为3文件：Kconfig.projbuild、current_sense_settings.hpp、README.md。
- 00仅检测，不创建电机/PWM对象，始终关闭共享使能。其他例程自动启动，初始目标为0；
  位置模式可能继续回零。05保留开环运行时限；双轴逐轴校准后才共同使能。
- 06和09_position_torque保留位置误差到限幅Uq/Iq；09_position_current与10使用级联位置控制。
  单轴T设置目标；双轴T/U分别设置M0/M1；R查询，?列命令，回显由原生Commander提供。
- 主机测试55/55通过：BSP、采样配置及全部例程的启动、模式、目标传递、失败清理。
  新测试还覆盖双轴独立目标/顺序校准、直接位置输出限幅、00禁止输出和05超时。
  测试执行真实app_main，外设/FOC和Commander解析由替身代替，不验证实际串口和电气响应。
- 代码审查发现并修复05的版本差异：当前arduino-foc2.4在loopFOC更新实际相电压，
  不能仅照旧官方开环示例调用move。新增输出更新断言先失败、修复后通过。
- 全部11个例程均通过标准idf.py build、链接和分区检查；05修复后已单独重新构建。
  12个示例C++文件格式检查、目录结构检查及git diff --check通过。
- 构建使用外部SDK v5.5.4-1037-g1576525dac；依赖版本不变，仓库锁文件保留5.5.2基线。
  产物大小与哈希见[native-validation-results.json](native-validation-results.json)。
- 未烧录、未测实物、未运行云端CI。旧应用的运行期磁场检查、故障锁存、软件过流计数和
  耗时停机不再适用；校准期间不处理串口，零目标不代表切断使能。

## 07/08 原生 SimpleFOC 单循环入口（2026-12-01，阶段记录）

- 按用户确认的官方用法，上电自动初始化和校准，目标初始为0；直接使用原生AS5600、
  Commander和08的InlineCurrentSense。无独立RX任务、命令队列、自定义传感器包装或启停状态机。
- 07/08的main.cpp分别为110/139行；初始化、模式参数与loopFOC/move/command.run直接可见。
  T设置/查询目标，R查询目标与测量值，输入回显由原生Commander提供。
- 主机测试17/17通过，其中8项新测试执行真实app_main和目标回调，替换硬件/FOC边界。
  覆盖自动校准、零目标、0.005→0.001目标传递、非有限/越界拒绝和初始化/校准失败。
  Commander.run/add为桩；测试不证明真实串口解析、硬件时序或实际电流跟踪。
- 格式检查17个共享/原生入口文件通过，结构检查及git diff --check通过。
- 07、08及保留原共享应用的10_dual_position_current均通过idf.py build、链接和分区检查。
  应用大小分别为0x6f430、0x729e0和0x71ad0字节。
- 本机构建使用外部ESP-IDF v5.5.4-1037-g1576525dac、原锁定组件版本；仓库锁文件保留5.5.2基线。
  本机07/08已有sdkconfig的I2C等待时间设为50ms，新defaults也为50ms。
- 独立源码审查未发现剩余阻塞问题。未运行云端CI，未烧录或验证实物。
- 单循环校准期间不处理串口。T0只设零目标；旧应用的磁场检查、运行期故障锁存、
  软件过流计数和超时停机不适用于07/08。真实响应速度和电流表现仍需上板测量。

## examples/common可读性与模块拆分（历史记录）

- 首轮仅格式化7个原有C++文件，非注释token与旧实现一致；随后再拆分模块。
- 对外头文件只保留app.hpp/example.hpp，内部拆分Console、Session、MotorControl和
  CheckedAS5600；头文件补充单位、所有权、任务上下文和故障行为说明。
- clang-format 19.1.7检查13个最终C++文件通过；结构检查和7项主机测试通过。
  主机测试不模拟UART任务并发、真实I2C或电机硬件。
- 全部11个FOC示例通过标准 `idf.py build` 编译、链接和分区检查。
  SDK仍为外部 `v5.5.4-1037-g1576525dac`；本轮未修改或复编译独立BSP示例。
- 对10个关键函数按命名/常量替换和排版展开后比对，执行语句与旧实现一致；
  独立review未发现控制参数、启停/校准顺序、任务优先级或调度周期的行为回归。
- 一个双轴示例曾遇到组件服务器返回无效JSON，重试后构建成功，没有因此改动源码。
- CI增加固定版本的格式检查，云端CI尚未执行；未烧录，也没有实物时序验证。

下面的BSP源码和产物哈希属于先前整合阶段，不代表本次common重构后的产物。

## BSP与示例整合（历史记录）

- `components/` 仅保留dengfoc_v4；应用和状态机源码已移到examples/common并编入各main。
- Linux主机测试7/7通过：命令状态、板级描述、四种采样参数配置，以及真实BSP C代码的
  gate/I2C生命周期。SDK替身覆盖初始化失败重试、重复初始化、旧启动代数拒绝、GPIO使能失败、
  双总线与删除失败；不模拟FreeRTOS并发或真实电气时序。C为GCC 9.5.0，C++为GCC 11.4.0。
- 全部11个电机示例从各自目录通过标准 `idf.py build` 完成编译、链接和分区检查。
- BSP自带board_info示例同样完成构建。构建元数据确认其不包含esp_simplefoc/arduino-foc；
  电机示例包含BSP和SimpleFOC，不再包含旧boards/foc_core/esp_idf应用组件。
- 使用外部SDK `v5.5.4-1037-g1576525dac`，Xtensa GCC 14.2.0
  （`esp-14.2.0_20260121`）。CI仍固定5.5.2，本轮没有运行云端CI。
- 原有示例锁文件保留5.5.2基线，同时更新组件manifest哈希；新board_info锁文件记录本轮5.5.4。
- 结构检查、12份资料哈希检查和独立代码review通过。未烧录、未运行monitor、未连接电机。
- 本轮产物大小、SHA256和源文件哈希见 [bsp-validation-results.json](bsp-validation-results.json)。
  这些哈希对应后续添加Apache-2.0许可声明之前的构建；许可更新只修改声明、注释和元数据，
  不改变运行逻辑，因此该次更新未重新编译固件。

## 分提交快照复核（2026-11-30）

为检查提交之间没有缺失依赖，从Git暂存区分别导出独立源码快照：

- `fc50eb0`：保留旧工程结构，新增独立BSP；3项主机测试、
  旧结构检查及BSP board_info的完整固件构建通过。
- `af36eb2`：电机示例迁移完成；7项主机测试、结构/资料检查及00_board_check的
  完整固件构建通过。此快照包含Apache-2.0声明。
- 两次复核使用上面记录的外部5.5.4开发SDK，仅构建，不烧录。完整11项示例矩阵结果仍见上节。

以下均为整合前的历史验证记录，不替代上面的当前结果。

## 板级解耦与标准构建入口复查（2026-11-30）

- Linux 主机 GCC 11.4.0：独立 core / board 测试及四种采样配置测试共6项通过。
  覆盖板级默认、单项覆盖、双项覆盖和无效采样参数；core 测试不再使用 board 头文件或源文件。
- 从 `examples/00_board_check` 直接执行 `idf.py build`，编译、链接和分区检查通过，
  app 为465152字节；没有使用 Python 构建包装脚本。
- 本次使用仓库外 `/home/yhzhu/esp/esp-idf`，版本 `v5.5.4-1037-g1576525dac`，
  Xtensa GCC 14.2.0（`esp-14.2.0_20260121`）。仓库文档、CI和锁文件仍保留5.5.2基线。
- 新生成 sdkconfig 的 `FOC_SHUNT_MOHM` / `FOC_CURRENT_GAIN` 均为0，使用 board 默认值。
- 11个示例结构检查通过；CI已改为在示例目录执行 `idf.py build`，本次没有运行云端CI。
- 本次未重新编译其他10个示例，未执行 flash / monitor，也没有实物验证。

以下为改动前的5.5.2构建记录，`validation-results.json` 保留对应的历史产物校验值。

## 环境

- Windows x64，ESP-IDF v5.5.2，ESP32 target。
- IDF源码提交：`30aaf64524299d3bde422ca9a2848090d1bc5d0f`。
- Xtensa GCC 14.2.0，工具版本 `esp-14.2.0_20251107`。
- esp_simplefoc 1.4.2，arduino-foc 2.4.0~1，i2c_bus 1.5.2，iqmath 1.11.0~1。
- 每个example均保留dependencies.lock，不修改下载的组件源码。

## 已完成

- 全部11个示例完成ESP32编译、链接及分区容量检查；启动前磁场复查改动已包含在各固件中。
- C++17核心测试通过：命令解析、NaN/越界目标拒绝、故障锁定、启停状态、双轴目标独立、位置启动保持、V4引脚映射。
  本机使用Zig 0.14.1的C++前端，开启`-Wall -Wextra -Werror`且不关闭assert。
- 11个独立示例目录和core/board平台边界检查通过。
- 12份数据手册PDF文件头及SHA256检查通过。
- 构建脚本支持`example -p PORT flash monitor`的参数顺序；本轮未执行烧录。

| 示例 | 完整构建 | app大小（字节） |
|---|---|---|
| `00_board_check` | 通过 | 464944 |
| `05_openloop_velocity` | 通过 | 464944 |
| `06_position_voltage` | 通过 | 464976 |
| `07_velocity_voltage` | 通过 | 464976 |
| `08_current_torque` | 通过 | 464976 |
| `09_velocity_current` | 通过 | 464976 |
| `09_position_current` | 通过 | 464976 |
| `09_position_torque` | 通过 | 464976 |
| `10_dual_position_current` | 通过 | 464992 |
| `11_svpwm_current` | 通过 | 464976 |
| `11_dual_svpwm_current` | 通过 | 464976 |

各产物校验值见 `validation-results.json`。二进制、下载组件和构建目录不纳入Git；校验值仅记录本轮产物，不保证不同时间/环境构建逐字节一致。
GitHub Actions矩阵已配置；本地验证不代表GitHub云端工作流已经执行。

## 尚未验证

未连接开发板、未烧录、未驱动电机。尚未测量编码器方向与零角、电流比例和相序、实际控制周期、
GPIO12关断延迟、功率波形、温升、双电机带载稳定性。PID保守初值需要实物整定。

当前实现是学习/上板基线：1ms任务周期目标、20kHz PWM、ADC顺序采样。
不能将编译成功解释为高带宽电流环、实时性或硬件保护已经验证。
