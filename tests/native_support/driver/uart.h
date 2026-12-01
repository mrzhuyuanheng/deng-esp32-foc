#pragma once
#include "esp_simplefoc.h"
#include "freertos/FreeRTOS.h"
#include <deque>
#define UART_NUM_0 0
inline std::deque<uint8_t> fake_uart_rx;

inline int uart_read_bytes(int, void *data, unsigned, unsigned)
{
    if (fake_uart_rx.empty()) {
        for (const auto& command : fake_commands) {
            fake_uart_rx.push_back(command.first);
            for (char c : command.second) {
                fake_uart_rx.push_back(c);
            }
        }
        fake_commands.clear();
    }
    if (fake_uart_rx.empty()) {
        throw FakeTaskYield{};
    }
    *static_cast<uint8_t *>(data) = fake_uart_rx.front();
    fake_uart_rx.pop_front();
    return 1;
}

inline std::string fake_uart_tx;

inline int uart_write_bytes(int, const void *data, unsigned size)
{
    fake_uart_tx.append(static_cast<const char *>(data), size);
    return size;
}
