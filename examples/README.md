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

每个目录都是独立 ESP-IDF 工程。全部共享 board、platform、core；请先运行 00_board_check。
