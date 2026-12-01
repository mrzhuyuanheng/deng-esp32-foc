#pragma once
#include "freertos/FreeRTOS.h"
#include "esp_simplefoc.h"
#include <algorithm>

struct FakeTask
{
    void (*entry)(void *);
    std::string name;
    int core;
    void *arg = nullptr;
    bool alive = true;
};

inline std::vector<FakeTask *> fake_aux_tasks;
inline void (*fake_console_entry)(void *) = nullptr;
inline bool fake_task_create_ok = true;
inline std::string fake_task_fail_name;

inline void fake_dispatch(unsigned delay)
{
    const int previous_core = fake_core;
    // RX优先于TX；此替身验证数据路径与任务归属，不模拟真实抢占时序。
    for (auto it = fake_aux_tasks.rbegin(); it != fake_aux_tasks.rend(); ++it) {
        auto *task = *it;
        if (!task->alive) {
            continue;
        }
        fake_core = task->core;
        fake_in_console = true;
        try {
            task->entry(task->arg);
        } catch (const FakeTaskYield&) {
        }
        fake_in_console = false;
    }
    fake_core = previous_core;
    if (fake_delay_hook) {
        fake_delay_hook(delay);
    }
}

inline void vTaskDelay(unsigned t)
{
    if (fake_in_console) {
        throw FakeTaskYield{};
    }
    fake_time_us += t * 1000;
    fake_dispatch(t);
}

inline void vTaskDelayUntil(TickType_t *t, unsigned n)
{
    *t += n;
    fake_time_us = std::max(fake_time_us, static_cast<int64_t>(*t) * 1000);
    fake_dispatch(n);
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

inline int xTaskCreatePinnedToCore(void (*entry)(void *),
                                   const char *name,
                                   unsigned,
                                   void *arg,
                                   unsigned,
                                   TaskHandle_t *handle,
                                   int core)
{
    if (fake_task_fail_name == name ||
        (!fake_task_create_ok && std::string(name) != "foc_control")) {
        return 0;
    }
    if (std::string(name) == "foc_control") {
        fake_core = core;
        entry(arg);
    } else {
        auto *task = new FakeTask{entry, name, core, arg};
        fake_aux_tasks.push_back(task);
        if (std::string(name) == "console_rx") {
            fake_console_entry = entry;
        }
        if (handle) {
            *handle = task;
        }
    }
    return pdPASS;
}

inline void vTaskDelete(TaskHandle_t handle)
{
    if (handle) {
        static_cast<FakeTask *>(handle)->alive = false;
    }
}
