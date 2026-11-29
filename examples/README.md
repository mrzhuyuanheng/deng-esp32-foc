# 示例

所有示例共享同一控制核心，由 platform 选择构建。以下课程编号保留原资料含义。

| 目录 | 内容 | 轴数 |
|---|---|---|
| [00_board_check](00_board_check) | 板级检测：双 AS5600 与四路相电流，始终禁止功率输出 | 2 |
| [05_openloop_velocity](05_openloop_velocity) | 单电机开环速度 | 1 |
| [06_position_voltage](06_position_voltage) | 位置误差直接产生 q 轴电压 | 1 |
| [07_velocity_voltage](07_velocity_voltage) | 速度闭环，输出 q 轴电压 | 1 |
| [08_current_torque](08_current_torque) | dq 电流闭环，目标为 Iq | 1 |
| [09_velocity_current](09_velocity_current) | 速度—电流级联控制 | 1 |
| [09_position_current](09_position_current) | 位置—速度—电流级联控制 | 1 |
| [09_position_torque](09_position_torque) | 位置误差直接产生 Iq 目标 | 1 |
| [10_dual_position_current](10_dual_position_current) | 双电机位置—速度—电流控制 | 2 |
| [11_svpwm_current](11_svpwm_current) | 单电机 SVPWM 电流力矩 | 1 |
| [11_dual_svpwm_current](11_dual_svpwm_current) | 双电机 SVPWM 电流力矩 | 2 |

ESP32：`python tools/build.py <目录名> build`。STM32：以 catalog 中同一索引传给 `foc_create`。
增加示例时同步 catalog、index.json、子目录 example.hpp 和 CI 构建列表。
