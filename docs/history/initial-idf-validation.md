# 历史：重构前 ESP-IDF 版本验证

仅适用于提交13d7e87，不是当前架构的验证结果。

日期：2026-11-29至2026-11-30。此记录区分构建验证与实物验证。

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

旧产物校验值保存在提交 `13d7e87` 的 `docs/validation-results.json` 中。二进制、下载组件和构建目录不纳入Git；校验值不保证不同环境构建逐字节一致。
GitHub Actions矩阵已配置；本地验证不代表GitHub云端工作流已经执行。

## 尚未验证

未连接开发板、未烧录、未驱动电机。尚未测量编码器方向与零角、电流比例和相序、实际控制周期、
GPIO12关断延迟、功率波形、温升、双电机带载稳定性。PID保守初值需要实物整定。

当前实现是学习/上板基线：1ms任务周期目标、20kHz PWM、ADC顺序采样。
不能将编译成功解释为高带宽电流环、实时性或硬件保护已经验证。
