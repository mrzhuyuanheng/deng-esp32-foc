#include "foc/app.hpp"
#include "console.hpp"
#include "motor_control.hpp"
#include "session.hpp"
#include "bsp/esp-bsp.h"
#include "sdkconfig.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <cstdio>

namespace foc {
namespace {
constexpr uint32_t kControlPeriodMs = 1;
constexpr uint32_t kControlBudgetUs = 1000;
constexpr unsigned kConsecutiveOverrunLimit = 10;
constexpr int64_t kIdleSampleIntervalUs = 100000;
constexpr int64_t kDiagnosticIntervalUs = 1000000;
constexpr unsigned kControlTaskPriority = 8;
} // namespace

void run_example(const Example& example)
{
    setvbuf(stdout, nullptr, _IOLBF, 0);
    if (bsp_motor_gate_init() != ESP_OK) {
        std::puts("board GPIO init failed");
        return;
    }
    const auto& b = *bsp_board_get_config();
    Console::print_startup(example, b);
    static idf::MotorControl motor(example);
    if (!motor.init()) {
        motor.stop();
        std::puts("Initialization failed: check AS5600 magnet/I2C, current module/offsets, "
                  "configuration. Reset after correcting.");
        return;
    }
    // 接收任务可以并发关使能，但不能操作电机对象和Session。
    static Console console;
    const auto console_result = console.init(b);
    if (console_result != ConsoleInitResult::ok) {
        motor.stop();
        std::puts(console_result == ConsoleInitResult::uart_error
                      ? "UART initialization failed"
                      : "Console task allocation failed");
        return;
    }
    Limits limits{
        static_cast<float>(CONFIG_FOC_SPEED_LIMIT), CONFIG_FOC_CURRENT_MA / 1000.0f, 1000};
    Session session(example, limits, motor);
    Console::print_help();
    vTaskPrioritySet(nullptr, kControlTaskPriority);
    TickType_t wake = xTaskGetTickCount();
    uint32_t max_step_us = 0;
    uint32_t overruns = 0;
    uint32_t period_us = 0;
    uint32_t processed_epoch = bsp_motor_gate_generation();
    unsigned consecutive_overruns = 0;
    int64_t last_step = 0;
    int64_t last_idle = 0;
    int64_t last_diag = 0;
    for (;;) {
        // 先处理跨任务的停止，再消费命令；对齐期间收到stop也能在此同步状态。
        if (bsp_motor_gate_generation() != processed_epoch) {
            session.command({CommandKind::stop});
            processed_epoch = bsp_motor_gate_generation();
        }
        CommandEvent event{};
        if (console.receive(event)) {
            // status只读状态；其他旧代数命令必须丢弃，防止stop前的start重新使能。
            if (event.command.kind == CommandKind::status) {
                Console::print_status(example, session, motor, max_step_us, overruns, period_us);
            } else if (event.generation != bsp_motor_gate_generation() &&
                       event.command.kind != CommandKind::stop) {
                std::puts("stale command discarded after stop");
            } else {
                motor.set_start_generation(event.generation);
                std::puts(session.command(event.command));
                if (event.command.kind == CommandKind::start) {
                    wake = xTaskGetTickCount();
                    last_step = 0;
                    consecutive_overruns = 0;
                }
            }
        }
        // 控制、空闲采样和诊断输出保持原来的周期与先后顺序。
        auto now = esp_timer_get_time();
        if (session.state() == State::running) {
            if (last_step) {
                period_us = static_cast<uint32_t>(now - last_step);
            }
            last_step = now;
            session.step();
            auto elapsed = static_cast<uint32_t>(esp_timer_get_time() - now);
            max_step_us = std::max(max_step_us, elapsed);
            if (elapsed >= kControlBudgetUs) {
                ++overruns;
                ++consecutive_overruns;
            } else {
                consecutive_overruns = 0;
            }
            if (consecutive_overruns >= kConsecutiveOverrunLimit) {
                session.trip();
                motor.set_fault_reason(FaultReason::timing_overrun);
            }
            if (session.state() == State::fault) {
                if (motor.fault_reason() == FaultReason::overcurrent) {
                    std::printf("fault: overcurrent ia=%.3fA ib=%.3fA; reset after inspection\n",
                                 static_cast<double>(motor.fault_ia()),
                                 static_cast<double>(motor.fault_ib()));
                } else {
                    std::printf("fault: %s; reset after inspection\n",
                                 fault_reason_text(motor.fault_reason()));
                }
            }
        } else if (now - last_idle >= kIdleSampleIntervalUs) {
            motor.sample_idle();
            last_idle = now;
            last_step = 0;
        }
        if (example.mode == Mode::diagnostics && now - last_diag >= kDiagnosticIntervalUs) {
            Console::print_status(example, session, motor, max_step_us, overruns, period_us);
            last_diag = now;
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(kControlPeriodMs));
    }
}

} // namespace foc
