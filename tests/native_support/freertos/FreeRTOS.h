#pragma once
#include <cstdint>
using TickType_t = uint32_t;
#define pdTRUE 1
#define pdPASS 1
#define pdMS_TO_TICKS(x) (x)

// 主机测试协作调度，不模拟 SMP 抢占；实际时序由板端回归验证。
using portMUX_TYPE = unsigned;
#define portMUX_INITIALIZER_UNLOCKED 0

inline void portENTER_CRITICAL(portMUX_TYPE *) {}

inline void portEXIT_CRITICAL(portMUX_TYPE *) {}

inline int fake_core = 0;

inline int xPortGetCoreID()
{
    return fake_core;
}

#define portMAX_DELAY 0xffffffffu

struct FakeTaskYield
{
};

using TaskHandle_t = void *;
