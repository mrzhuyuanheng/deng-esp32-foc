#pragma once
#include "freertos/FreeRTOS.h"
#include "esp_simplefoc.h"

inline void vTaskDelay(unsigned t)
{
    fake_time_us += t * 1000;
    if (fake_delay_hook) {
        fake_delay_hook(t);
    }
}

inline void vTaskDelayUntil(TickType_t *t, unsigned n)
{
    *t += n;
    fake_time_us += n * 1000;
}

inline TickType_t xTaskGetTickCount()
{
    return fake_time_us / 1000;
}

inline void vTaskPrioritySet(void *, unsigned) {}

inline int xTaskCreate(void (*)(void *), const char *, unsigned, void *, unsigned, void *)
{
    return pdPASS;
}
