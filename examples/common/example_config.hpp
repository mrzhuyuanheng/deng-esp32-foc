#pragma once

#include "example.hpp"
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace foc::detail {
// 公共执行函数内部使用的参数规则；示例入口只需包含 example.hpp。
// 这些函数不创建外设、不使能电机，也不运行控制循环。
bool valid_config(const ExampleConfig& config);

// 指令输入目标的单位/限幅；直接位置映射的输入始终是 rad，而输出可能是 V 或 A。
const char *target_unit(const ExampleConfig& config);
float target_limit(const ExampleConfig& config);

// 将 CONFIG_FOC_* 数值写入原生对象；调用者负责 init/link 和校准。
void configure_motor(BLDCMotor& motor, const ExampleConfig& config);

// 严格解析命令目标，失败时保留原值。
inline bool parse_target(const char *text, float limit, float& result)
{
    char *end = nullptr;
    const float value = std::strtof(text, &end);
    if (end == text || !std::isfinite(value) || std::fabs(value) > limit) {
        return false;
    }
    while (*end && std::isspace(static_cast<unsigned char>(*end))) {
        ++end;
    }
    if (*end) {
        return false;
    }
    result = value;
    return true;
}

} // namespace foc::detail
