#pragma once
#include "esp_simplefoc.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <atomic>
#include <cstring>

namespace foc::detail {
// 单一RX生产者、单一TX消费者；只在启动时分配队列。队列满时丢整行，不阻塞控制/接收。
class AsyncConsole : public Stream
{
public:
    enum class Kind
    {
        text,
        status,
        diagnostics
    };

    struct Reply
    {
        Kind kind = Kind::text;
        char text[256] = {};
    };

    std::atomic<uint32_t> dropped{0}, coalesced{0};

    bool begin()
    {
        queue_ = xQueueCreate(16, sizeof(Reply));
        return queue_ != nullptr;
    }

    void end()
    {
        if (queue_) {
            vQueueDelete(queue_);
        }
        queue_ = nullptr;
    }

    bool receive(Reply& reply)
    {
        if (xQueueReceive(queue_, &reply, portMAX_DELAY) != pdTRUE) {
            return false;
        }
        if (reply.kind == Kind::status) {
            status_pending_.store(false);
        }
        if (reply.kind == Kind::diagnostics) {
            diagnostics_pending_.store(false);
        }
        return true;
    }

    void request(Kind kind)
    {
        // 接走Commander @3已写入但未换行的命令前缀，避免粘到下一次回显。
        Reply reply = line_;
        reply.text[used_] = 0;
        reply.kind = kind;
        used_ = 0;
        overflow_ = false;
        enqueue_request(reply);
    }

    // 业务任务可发布不带Commander前缀的查询；不访问RX独占的行缓冲。
    void post(Kind kind)
    {
        Reply reply;
        reply.kind = kind;
        enqueue_request(reply);
    }

private:
    void enqueue_request(const Reply& reply)
    {
        auto& pending = reply.kind == Kind::status ? status_pending_ : diagnostics_pending_;
        if (pending.exchange(true)) {
            ++coalesced;
            return;
        }
        if (xQueueSend(queue_, &reply, 0) != pdTRUE) {
            pending.store(false);
            ++dropped;
        }
    }

public:
    void finish_line()
    {
        if (used_) {
            write('\n');
        }
    }

    int receive_byte()
    {
        uint8_t byte;
        return uart_read_bytes(UART_NUM_0, &byte, 1, portMAX_DELAY) == 1 ? byte : -1;
    }

    int available() override
    {
        return 0;
    }

    int read() override
    {
        return -1;
    }

    size_t write(uint8_t byte) override
    {
        if (used_ < sizeof(line_.text) - 1) {
            line_.text[used_++] = static_cast<char>(byte);
        } else {
            overflow_ = true;
        }
        if (byte == '\n') {
            line_.text[used_] = 0;
            if (overflow_ || xQueueSend(queue_, &line_, 0) != pdTRUE) {
                ++dropped;
            }
            used_ = 0;
            overflow_ = false;
        }
        return 1;
    }

    size_t write(const uint8_t *data, size_t size) override
    {
        for (size_t i = 0; i < size; ++i) {
            write(data[i]);
        }
        return size;
    }

private:
    QueueHandle_t queue_ = nullptr;
    Reply line_;
    size_t used_ = 0;
    bool overflow_ = false;
    std::atomic<bool> status_pending_{false}, diagnostics_pending_{false};
};
} // namespace foc::detail
