#pragma once
#include "bsp/config.h"
#include "sdkconfig.h"
#include <cmath>

namespace foc::idf {
struct CurrentSenseSettings {
    float shunt_ohms;
    float gain;

    bool valid() const {
        return std::isfinite(shunt_ohms) && shunt_ohms > 0 &&
               std::isfinite(gain) && gain > 0;
    }
};

// Zero means board default. Retain positive values from existing sdkconfig files.
inline CurrentSenseSettings current_sense_settings(const bsp_board_config_t& b) {
    return {
        CONFIG_FOC_SHUNT_MOHM == 0 ? b.shunt_ohms : CONFIG_FOC_SHUNT_MOHM / 1000.0f,
        CONFIG_FOC_CURRENT_GAIN == 0 ? b.current_gain : static_cast<float>(CONFIG_FOC_CURRENT_GAIN)
    };
}
}
