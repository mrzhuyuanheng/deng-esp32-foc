#pragma once
#include "bsp/config.h"
#include "sdkconfig.h"
#include <cmath>

namespace foc::idf {
struct CurrentSenseSettings
{
    float shunt_ohms; ///< Ω，采样电阻。
    float gain;       ///< V/V，电流放大器电压增益。

    bool valid() const
    {
        return std::isfinite(shunt_ohms) && shunt_ohms > 0 && std::isfinite(gain) && gain > 0;
    }
};

/// 0表示采用板级默认值；已有sdkconfig中的正数继续作为显式覆盖值。
/// 启动日志和电流采样对象都使用此解析结果，避免两套参数来源。
inline CurrentSenseSettings current_sense_settings(const bsp_board_config_t& b)
{
    return {CONFIG_FOC_SHUNT_MOHM == 0 ? b.shunt_ohms : CONFIG_FOC_SHUNT_MOHM / 1000.0f,
            CONFIG_FOC_CURRENT_GAIN == 0 ? b.current_gain
                                         : static_cast<float>(CONFIG_FOC_CURRENT_GAIN)};
}
} // namespace foc::idf
