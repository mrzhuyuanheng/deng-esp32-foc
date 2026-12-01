#pragma once
#include "async_console.hpp"
#include "esp_timer.h"
#include "freertos/task.h"

namespace foc {
// 公共UART0收发服务，不拥有电机/传感器。对象与回调上下文须存活到复位。
// RX独占Stream写入与line回调；TX独占物理发送与reply回调。
class SerialConsole : public detail::AsyncConsole
{
public:
    using LineHandler = void (*)(void *, char *, int64_t);
    using ReplyHandler = void (*)(void *, Kind);
    std::atomic<uint32_t> rx_errors{0};

    // UART驱动由调用方预先安装。只启动一次；失败后复位，不支持重试/运行期销毁。
    bool start(void *context, LineHandler line, ReplyHandler reply)
    {
        if (started_ || !line || !reply) {
            return false;
        }
        started_ = true;
        context_ = context;
        on_line_ = line;
        on_reply_ = reply;
        if (!begin()) {
            return false;
        }
        TaskHandle_t transmitter = nullptr;
        if (xTaskCreatePinnedToCore(transmit_task, "console_tx", 4096, this, 1, &transmitter, 0) !=
            pdPASS) {
            end();
            return false;
        }
        if (xTaskCreatePinnedToCore(receive_task, "console_rx", 4096, this, 3, nullptr, 0) !=
            pdPASS) {
            // 跨核删除可能延迟；队列保留至复位，避免TX仍在访问时释放。
            vTaskDelete(transmitter);
            return false;
        }
        return true;
    }

private:
    static void receive_task(void *arg)
    {
        auto& self = *static_cast<SerialConsole *>(arg);
        while (true) {
            const int byte = self.receive_byte();
            if (byte < 0) {
                continue;
            }
            if (byte == '\r' || byte == '\n') {
                if (self.discard_) {
                    ++self.rx_errors;
                    self.println("invalid or overlong line; discarded");
                } else if (self.used_) {
                    self.line_[self.used_++] = '\n';
                    self.line_[self.used_] = 0;
                    self.on_line_(self.context_, self.line_, esp_timer_get_time());
                }
                self.used_ = 0;
                self.discard_ = false;
            } else if (!self.discard_) {
                if (byte == 0 || self.used_ == sizeof(self.line_) - 2) {
                    self.discard_ = true;
                } else {
                    self.line_[self.used_++] = static_cast<char>(byte);
                }
            }
        }
    }

    static void transmit_task(void *arg)
    {
        auto& self = *static_cast<SerialConsole *>(arg);
        Reply reply;
        while (true) {
            if (!self.receive(reply)) {
                continue;
            }
            uart_write_bytes(UART_NUM_0, reply.text, std::strlen(reply.text));
            if (reply.kind != Kind::text) {
                self.on_reply_(self.context_, reply.kind);
            }
        }
    }

    void *context_ = nullptr;
    LineHandler on_line_ = nullptr;
    ReplyHandler on_reply_ = nullptr;
    bool started_ = false, discard_ = false;
    char line_[64] = {};
    size_t used_ = 0;
};
} // namespace foc
