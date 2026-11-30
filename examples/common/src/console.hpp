#pragma once

#include "session.hpp"
#include "bsp/config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <cstdint>

namespace foc {

namespace idf {
class MotorControl;
}

/// 接收任务只提交命令及当时的停止代数，不调用 MotorControl 或 Session。
struct CommandEvent
{
    Command command;
    uint32_t generation;
};

enum class ConsoleInitResult
{
    ok,
    uart_error,
    task_error,
};

/// UART、接收任务和命令队列的应用级封装。当前是启动一次、运行到复位的对象，
/// 必须拥有静态生命周期；不提供任务运行期间的销毁或重初始化。
class Console
{
public:
    Console() = default;
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    ConsoleInitResult init(const bsp_board_config_t& board);
    bool receive(CommandEvent& event); ///< 控制任务非阻塞读取，每次最多取一条。

    static void print_startup(const Example& example, const bsp_board_config_t& board);
    static void print_help();
    static void print_status(const Example& example,
                             const Session& session,
                             const idf::MotorControl& motor,
                             uint32_t max_step_us,
                             uint32_t overruns,
                             uint32_t period_us);

private:
    static void reader_task(void *context);
    void read_loop();

    QueueHandle_t commands_ = nullptr;
};

} // namespace foc
