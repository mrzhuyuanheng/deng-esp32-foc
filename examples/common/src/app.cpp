#include "foc/app.hpp"
#include "backend.hpp"
#include "current_sense_settings.hpp"
#include "sdkconfig.h"
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace foc {
namespace {
struct Event { Command command; uint32_t epoch; };
QueueHandle_t commands;

void serial_reader(void*) {
    char line[96] = {};
    size_t length = 0;
    bool overflow = false;
    for (;;) {
        uint8_t ch = 0;
        if (uart_read_bytes(UART_NUM_0, &ch, 1, pdMS_TO_TICKS(20)) <= 0) continue;
        if (ch == '\r') continue;
        if (ch == '\n') {
            if (overflow) { std::puts("line too long; discarded"); }
            else if (length) {
                line[length] = 0;
                auto c = parse_command(line);
                if (c.kind == CommandKind::stop) {
                    // Cut both bridges immediately, even inside initFOC() calibration.
                    bsp_motor_gate_emergency_stop();
                    xQueueReset(commands);
                }
                Event e {c, bsp_motor_gate_generation()};
                if (xQueueSend(commands, &e, 0) != pdTRUE) std::puts("command queue full; retry");
            }
            length = 0; overflow = false;
        } else if (!overflow) {
            if (ch < 32 || ch > 126 || length >= sizeof(line) - 1) overflow = true;
            else line[length++] = static_cast<char>(ch);
        }
    }
}
void print_status(const Example& e, const Session& session, const idf::Backend& backend,
                  uint32_t max_step_us, uint32_t overruns, uint32_t period_us) {
    std::printf("example=%s state=%s gate=%d step_max_us=%lu period_last_us=%lu overruns=%lu\n",
        e.name, session.state() == State::running ? "running" : session.state() == State::fault ? "fault" : "ready",
        bsp_motor_gate_is_enabled(), static_cast<unsigned long>(max_step_us), static_cast<unsigned long>(period_us),
        static_cast<unsigned long>(overruns));
    for (unsigned i = 0; i < e.axes; ++i) {
        const auto& s = backend.sample(i);
        std::printf("M%u target=%.4f %s angle=%.4f rad speed=%.4f rad/s iq=%.4f A id=%.4f A ia=%.4f A ib=%.4f A sensor=%s offsets=%.3f,%.3f V\n",
            i, static_cast<double>(session.target(i)), target_unit(e.mode),
            static_cast<double>(s.angle), static_cast<double>(s.velocity), static_cast<double>(s.iq),
            static_cast<double>(s.id), static_cast<double>(s.ia), static_cast<double>(s.ib),
            s.sensor_ok ? "ok" : "unused/fault", static_cast<double>(backend.offset(i, false)), static_cast<double>(backend.offset(i, true)));
    }
}
}
void run_example(const Example& example) {
    setvbuf(stdout, nullptr, _IOLBF, 0);
    if (bsp_motor_gate_init() != ESP_OK) { std::puts("board GPIO init failed"); return; }
    const auto& b = *bsp_board_get_config();
    const auto current_settings = idf::current_sense_settings(b);
    std::printf("\n%s | %s | ESP-IDF + esp_simplefoc 1.4.2 | 20kHz MCPWM\n", b.name, example.name);
    std::printf("supply=%.2fV output_limit=%.2fV current_limit=%.3fA shunt=%.3fmOhm (%s) gain=%.3f (%s)\n",
        CONFIG_FOC_BUS_MV / 1000.0, CONFIG_FOC_OUTPUT_MV / 1000.0, CONFIG_FOC_CURRENT_MA / 1000.0,
        static_cast<double>(current_settings.shunt_ohms) * 1000.0,
        CONFIG_FOC_SHUNT_MOHM == 0 ? "board" : "override",
        static_cast<double>(current_settings.gain), CONFIG_FOC_CURRENT_GAIN == 0 ? "board" : "override");
    std::puts("Boot is DISABLED. Verify wiring and menuconfig before start. Calibration can move the rotor.");
    static idf::Backend backend(example);
    if (!backend.init()) {
        backend.stop();
        std::puts("Initialization failed: check AS5600 magnet/I2C, current module/offsets, configuration. Reset after correcting.");
        return;
    }
    uart_config_t uart = {};
    uart.baud_rate = 115200; uart.data_bits = UART_DATA_8_BITS;
    uart.parity = UART_PARITY_DISABLE; uart.stop_bits = UART_STOP_BITS_1;
    uart.flow_ctrl = UART_HW_FLOWCTRL_DISABLE; uart.source_clk = UART_SCLK_DEFAULT;
    if (uart_param_config(UART_NUM_0, &uart) != ESP_OK ||
        uart_set_pin(UART_NUM_0, b.uart_tx, b.uart_rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK ||
        uart_driver_install(UART_NUM_0, 1024, 4096, 0, nullptr, 0) != ESP_OK) {
        backend.stop(); std::puts("UART initialization failed"); return;
    }
    // Buffer console output so a status line does not wait for every UART byte.
    uart_vfs_dev_use_driver(UART_NUM_0);
    commands = xQueueCreate(8, sizeof(Event));
    if (!commands || xTaskCreate(serial_reader, "foc_console", 4096, nullptr, 9, nullptr) != pdPASS) {
        backend.stop(); std::puts("Console task allocation failed"); return;
    }
    Limits limits {static_cast<float>(CONFIG_FOC_SPEED_LIMIT), CONFIG_FOC_CURRENT_MA / 1000.0f, 1000};
    Session session(example, limits, backend);
    std::puts("help | status | start | stop | target <0|1> <value> (newline terminated)");
    std::puts("position units=rad; speed=rad/s; torque current=A. stop affects BOTH motors.");
    vTaskPrioritySet(nullptr, 8);
    TickType_t wake = xTaskGetTickCount();
    uint32_t max_step_us = 0, overruns = 0, period_us = 0, processed_epoch = bsp_motor_gate_generation();
    unsigned consecutive_overruns = 0;
    int64_t last_step = 0, last_idle = 0, last_diag = 0;
    for (;;) {
        if (bsp_motor_gate_generation() != processed_epoch) {
            session.command({CommandKind::stop}); processed_epoch = bsp_motor_gate_generation();
        }
        Event e {};
        if (xQueueReceive(commands, &e, 0) == pdTRUE) {
            if (e.command.kind == CommandKind::status) print_status(example, session, backend, max_step_us, overruns, period_us);
            else if (e.epoch != bsp_motor_gate_generation() && e.command.kind != CommandKind::stop) std::puts("stale command discarded after stop");
            else {
                backend.arm_epoch(e.epoch);
                std::puts(session.command(e.command));
                if (e.command.kind == CommandKind::start) {
                    wake = xTaskGetTickCount(); last_step = 0; consecutive_overruns = 0;
                }
            }
        }
        auto now = esp_timer_get_time();
        if (session.state() == State::running) {
            if (last_step) period_us = static_cast<uint32_t>(now - last_step);
            last_step = now;
            session.step();
            auto elapsed = static_cast<uint32_t>(esp_timer_get_time() - now);
            max_step_us = std::max(max_step_us, elapsed);
            if (elapsed >= 1000) { ++overruns; ++consecutive_overruns; }
            else consecutive_overruns = 0;
            if (consecutive_overruns >= 10) { session.trip(); std::puts("control repeatedly exceeded 1ms; gate disabled"); }
            if (session.state() == State::fault) std::puts("fault latched (sensor/current/timing/open-loop timeout/stop during calibration); reset after inspection");
        } else if (now - last_idle >= 100000) {
            backend.sample_idle(); last_idle = now; last_step = 0;
        }
        if (example.mode == Mode::diagnostics && now - last_diag >= 1000000) {
            print_status(example, session, backend, max_step_us, overruns, period_us); last_diag = now;
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(1));
    }
}
}
