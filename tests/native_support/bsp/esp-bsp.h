#pragma once
#define ESP_OK 0
#include "bsp/config.h"
inline bool fake_gate = false;
inline unsigned fake_generation = 0;

inline int bsp_motor_gate_init()
{
    fake_gate = false;
    return 0;
}

inline void bsp_motor_gate_disable()
{
    fake_gate = false;
}

inline void bsp_motor_gate_emergency_stop()
{
    fake_gate = false;
    ++fake_generation;
}

inline bool bsp_motor_gate_is_enabled()
{
    return fake_gate;
}

inline unsigned bsp_motor_gate_generation()
{
    return fake_generation;
}

inline int bsp_motor_gate_enable(unsigned generation)
{
    if (generation != fake_generation) {
        return -1;
    }
    fake_gate = true;
    return 0;
}
