#pragma once
#include "esp_simplefoc.h"

inline int64_t esp_timer_get_time()
{
    return fake_time_us;
}
