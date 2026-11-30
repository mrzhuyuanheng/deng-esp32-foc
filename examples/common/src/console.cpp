#include "console.hpp"
#include "motor_control.hpp"
#include "current_sense_settings.hpp"
#include "bsp/esp-bsp.h"
#include "sdkconfig.h"
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "freertos/task.h"
#include <cstdio>

namespace foc {
namespace {
constexpr size_t kLineCapacity = 96;
constexpr uint32_t kReadTimeoutMs = 20;
constexpr unsigned kQueueCapacity = 8;
constexpr uint32_t kReaderStackBytes = 4096;
constexpr unsigned kReaderPriority = 9;
} // namespace

ConsoleInitResult Console::init(const bsp_board_config_t& b)
{
    uart_config_t uart = {};
    uart.baud_rate = 115200;
    uart.data_bits = UART_DATA_8_BITS;
    uart.parity = UART_PARITY_DISABLE;
    uart.stop_bits = UART_STOP_BITS_1;
    uart.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uart.source_clk = UART_SCLK_DEFAULT;
    if (uart_param_config(UART_NUM_0, &uart) != ESP_OK ||
        uart_set_pin(UART_NUM_0, b.uart_tx, b.uart_rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) !=
            ESP_OK ||
        uart_driver_install(UART_NUM_0, 1024, 4096, 0, nullptr, 0) != ESP_OK) {
        return ConsoleInitResult::uart_error;
    }
    // 发送缓冲降低逐字节等待，但status输出仍会占用控制任务时间。
    uart_vfs_dev_use_driver(UART_NUM_0);
    commands_ = xQueueCreate(kQueueCapacity, sizeof(CommandEvent));
    if (!commands_ ||
        xTaskCreate(
            reader_task, "foc_console", kReaderStackBytes, this, kReaderPriority, nullptr) !=
            pdPASS) {
        return ConsoleInitResult::task_error;
    }
    return ConsoleInitResult::ok;
}

bool Console::receive(CommandEvent& event)
{
    return xQueueReceive(commands_, &event, 0) == pdTRUE;
}

void Console::reader_task(void *context)
{
    static_cast<Console *>(context)->read_loop();
}

void Console::read_loop()
{
    char line[kLineCapacity] = {};
    size_t length = 0;
    bool overflow = false;
    for (;;) {
        uint8_t ch = 0;
        if (uart_read_bytes(UART_NUM_0, &ch, 1, pdMS_TO_TICKS(kReadTimeoutMs)) <= 0) {
            continue;
        }
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            if (overflow) {
                std::puts("line too long; discarded");
            } else if (length) {
                line[length] = 0;
                auto c = parse_command(line);
                if (c.kind == CommandKind::stop) {
                    // stop不能只排队：控制任务可能正阻塞于对齐，先直接关使能再清空旧命令。
                    bsp_motor_gate_emergency_stop();
                    xQueueReset(commands_);
                }
                CommandEvent e{c, bsp_motor_gate_generation()};
                if (xQueueSend(commands_, &e, 0) != pdTRUE) {
                    std::puts("command queue full; retry");
                }
            }
            length = 0;
            overflow = false;
        } else if (!overflow) {
            if (ch < 32 || ch > 126 || length >= sizeof(line) - 1) {
                overflow = true;
            } else {
                line[length++] = static_cast<char>(ch);
            }
        }
    }
}

void Console::print_startup(const Example& example, const bsp_board_config_t& b)
{
    const auto current_settings = idf::current_sense_settings(b);
    std::printf("\n%s | %s | ESP-IDF + esp_simplefoc 1.4.2 | 20kHz MCPWM\n", b.name, example.name);
    std::printf(
        "supply=%.2fV output_limit=%.2fV current_limit=%.3fA shunt=%.3fmOhm (%s) gain=%.3f (%s)\n",
        CONFIG_FOC_BUS_MV / 1000.0,
        CONFIG_FOC_OUTPUT_MV / 1000.0,
        CONFIG_FOC_CURRENT_MA / 1000.0,
        static_cast<double>(current_settings.shunt_ohms) * 1000.0,
        CONFIG_FOC_SHUNT_MOHM == 0 ? "board" : "override",
        static_cast<double>(current_settings.gain),
        CONFIG_FOC_CURRENT_GAIN == 0 ? "board" : "override");
    std::puts("Boot is DISABLED. Verify wiring and menuconfig before start. Calibration can move "
              "the rotor.");
}

void Console::print_help()
{
    std::puts("help | status | start | stop | target <0|1> <value> (newline terminated)");
    std::puts("position units=rad; speed=rad/s; torque current=A. stop affects BOTH motors.");
}

void Console::print_status(const Example& e,
                           const Session& session,
                           const idf::MotorControl& backend,
                           uint32_t max_step_us,
                           uint32_t overruns,
                           uint32_t period_us)
{
    std::printf("example=%s state=%s gate=%d step_max_us=%lu period_last_us=%lu overruns=%lu\n",
                e.name,
                session.state() == State::running ? "running"
                : session.state() == State::fault ? "fault"
                                                  : "ready",
                bsp_motor_gate_is_enabled(),
                static_cast<unsigned long>(max_step_us),
                static_cast<unsigned long>(period_us),
                static_cast<unsigned long>(overruns));
    for (unsigned i = 0; i < e.axes; ++i) {
        const auto& s = backend.sample(i);
        std::printf("M%u target=%.4f %s angle=%.4f rad speed=%.4f rad/s iq=%.4f A id=%.4f A "
                    "ia=%.4f A ib=%.4f A sensor=%s offsets=%.3f,%.3f V\n",
                    i,
                    static_cast<double>(session.target(i)),
                    target_unit(e.mode),
                    static_cast<double>(s.angle),
                    static_cast<double>(s.velocity),
                    static_cast<double>(s.iq),
                    static_cast<double>(s.id),
                    static_cast<double>(s.ia),
                    static_cast<double>(s.ib),
                    s.sensor_ok ? "ok" : "unused/fault",
                    static_cast<double>(backend.phase_offset_volts(i, CurrentPhase::a)),
                    static_cast<double>(backend.phase_offset_volts(i, CurrentPhase::b)));
    }
}

} // namespace foc
