#pragma once
#include "freertos/FreeRTOS.h"
#include <deque>
#include <vector>
#include <cstring>

struct FakeQueue
{
    unsigned capacity, item_size;
    std::deque<std::vector<uint8_t>> items;
};

using QueueHandle_t = FakeQueue *;
inline bool fake_queue_create_ok = true;

inline QueueHandle_t xQueueCreate(unsigned capacity, unsigned size)
{
    return fake_queue_create_ok ? new FakeQueue{capacity, size, {}} : nullptr;
}

inline int xQueueSend(QueueHandle_t queue, const void *data, unsigned)
{
    if (queue->items.size() == queue->capacity) {
        return 0;
    }
    const auto *bytes = static_cast<const uint8_t *>(data);
    queue->items.emplace_back(bytes, bytes + queue->item_size);
    return pdTRUE;
}

inline int xQueueReceive(QueueHandle_t queue, void *data, unsigned wait)
{
    if (queue->items.empty()) {
        if (wait) {
            throw FakeTaskYield{};
        }
        return 0;
    }
    std::memcpy(data, queue->items.front().data(), queue->item_size);
    queue->items.pop_front();
    return pdTRUE;
}

inline void vQueueDelete(QueueHandle_t queue)
{
    delete queue;
}
