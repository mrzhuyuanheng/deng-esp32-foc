# 示例索引

| 示例 | 功能 | 课程对应 |
|---|---|---|
| [00_board_check](00_board_check/README.md) | 板级检测：双 AS5600 与四路相电流，始终禁止功率输出 | 硬件预检 |
| [05_openloop_velocity](05_openloop_velocity/README.md) | 单电机开环速度 | 第五章 |
| [06_position_voltage](06_position_voltage/README.md) | 位置误差直接产生 q 轴电压 | 第六章两种代码组织合并为一个功能示例 |
| [07_velocity_voltage](07_velocity_voltage/README.md) | 速度闭环，输出 q 轴电压 | 第七章 |
| [08_current_torque](08_current_torque/README.md) | dq 电流闭环，目标为 Iq | 第八章 |
| [09_velocity_current](09_velocity_current/README.md) | 速度—电流级联控制 | 第九章速度模式 |
| [09_position_current](09_position_current/README.md) | 位置—速度—电流级联控制 | 第九章默认模式 |
| [09_position_torque](09_position_torque/README.md) | 位置误差直接产生 Iq 目标 | 第九章力位模式 |
| [10_dual_position_current](10_dual_position_current/README.md) | 双电机位置—速度—电流控制 | 第十章 |
| [11_svpwm_current](11_svpwm_current/README.md) | 单电机 SVPWM 电流力矩 | 第十一章单电机扩展 |
| [11_dual_svpwm_current](11_dual_svpwm_current/README.md) | 双电机 SVPWM 电流力矩 | 第十一章双电机示例；原目录重复 .ino 合并 |

表中每个目录都是独立ESP-IDF工程。10个控制main.cpp只保留配置和调用，
公共执行函数直接使用原生SimpleFOC与Commander；00保留独立只读诊断。
单轴T设置目标，双轴T/U分别设置M0/M1，R查询，?列出命令，输入回显开启。
控制例程上电自动运行/校准，目标初始为0；位置模式可能继续回零。
00始终禁止输出，仅提供R查询；05开环保留默认10秒运行时限。
common包含配置接口example.hpp和执行实现example.cpp，以及Kconfig、电流参数解析头文件和README。
BSP独立示例见[board_info](../components/dengfoc_v4/examples/board_info/README.md)。

激活仓库外的 ESP-IDF 5.5.2 环境后，从仓库根目录运行：

```sh
cd examples/00_board_check
idf.py menuconfig
idf.py build flash monitor
```

可用 `idf.py -p COM5 build flash monitor` 指定实际端口；其他示例只需进入对应目录。
每个示例有自己的 build/、sdkconfig 和依赖锁文件；
保留整个仓库，以便引用共享组件。
