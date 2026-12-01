#include "command_console.hpp"
#include "example_config.hpp"
#include "serial_console.hpp"
#include "esp_timer.h"
#include <cstdio>
#include <cinttypes>

namespace foc::detail {
namespace {
struct ConsoleRuntime
{
    ExampleConfig config;
    RuntimeExchange *exchange = nullptr;
    SerialConsole console;
    Commander command{Serial, '\n', true};
    int64_t received_at_us = 0;
};

ConsoleRuntime& runtime()
{
    static ConsoleRuntime instance;
    return instance;
}

void set_target(unsigned axis_index, char *args)
{
    auto& context = runtime();
    float target = context.exchange->target(axis_index);

    const bool query = !*args || *args == '\n' || *args == '\r';
    if (!query && !detail::parse_target(args, detail::target_limit(context.config), target)) {
        context.command.com_port->println("target rejected: invalid or outside configured limit");
        return;
    }
    if (!query && !context.exchange->submit_target(axis_index, target, context.received_at_us)) {
        context.command.com_port->println("control stopped; reset to run again");
        return;
    }
    // 先发布目标再产生回复；异步Stream按整行非阻塞入队。
    char query_args[] = "\n";
    context.command.scalar(&target, query_args);
}

void on_target(char *args)
{
    set_target(0, args); // T：M0。
}

void on_target1(char *args)
{
    set_target(1, args); // U：M1，仅在双轴时注册。
}

Snapshot read_snapshot()
{
    auto& context = runtime();
    auto snapshot = context.exchange->snapshot();
    if (!context.config.async_console) {
        // 同步T/R可在同一批执行：目标已接受，但move/FOC尚未应用。
        for (unsigned i = 0; i < context.config.axes; ++i) {
            snapshot.axes[i].target = context.exchange->target(i);
        }
    }
    return snapshot;
}

void print_status()
{
    const auto& config = runtime().config;
    const auto snapshot = read_snapshot();
    const char *applied = config.target_mapping == TargetMapping::position_to_voltage ? "applied_Uq"
                          : config.target_mapping == TargetMapping::position_to_current
                              ? "applied_Iq"
                              : "applied";
    for (unsigned i = 0; i < config.axes; ++i) {
        const auto& axis = snapshot.axes[i];
        std::printf("M%u target=%.6f %s %s=%.6f angle=%.6f rad speed=%.6f rad/s gate=%d\n",
                    i,
                    static_cast<double>(axis.target),
                    detail::target_unit(config),
                    applied,
                    static_cast<double>(axis.applied),
                    static_cast<double>(axis.angle),
                    static_cast<double>(axis.speed),
                    snapshot.gate);
        if (axis.has_current) {
            std::printf("Iq_set=%.6f A Iq=%.6f A Id=%.6f A Uq=%.6f V\n",
                        static_cast<double>(axis.iq_set),
                        static_cast<double>(axis.iq),
                        static_cast<double>(axis.id),
                        static_cast<double>(axis.uq));
        }
    }
}

void print_diagnostics();

void on_status(char *)
{
    auto& context = runtime();
    if (context.config.async_console) {
        context.console.request(detail::AsyncConsole::Kind::status);
    } else {
        print_status();
    }
}

void on_diagnostics(char *args)
{
    auto& context = runtime();
    if (args[0] == '0') {
        context.exchange->request_reset(!context.config.async_console);
        context.console.rx_errors.store(0);
        context.console.dropped.store(0);
        context.console.coalesced.store(0);
        if (context.config.async_console) {
            context.console.finish_line();
        }
        return;
    }
    if (context.config.async_console) {
        context.console.request(detail::AsyncConsole::Kind::diagnostics);
    } else {
        print_diagnostics();
    }
}

void print_diagnostics()
{
    auto& context = runtime();
    const auto report = context.exchange->diagnostics();
    const auto& commands = report.commands;
    const auto& snapshot = report.snapshot;
    const auto accepted = context.config.async_console ? report.accepted : 0;
    const auto rx_errors = context.console.rx_errors.load();
    std::printf("timing period avg=%" PRIu64 " max=%" PRId64 " us n=%" PRIu64 "; step max=%" PRId64
                " us; command max=%" PRId64 " us\n",
                snapshot.periods.average_us(),
                snapshot.periods.max_us,
                snapshot.periods.count,
                snapshot.steps.max_us,
                commands.max_us);
    std::printf("target_apply avg=%" PRIu64 " max=%" PRId64 " us samples=%" PRIu64 " seq=%" PRIu32
                " missed_periods=%" PRIu64 " tx_dropped=%" PRIu32 " coalesced=%" PRIu32
                " rx_errors=%" PRIu32 " accepted=%" PRIu32 "\n",
                snapshot.apply_latency.average_us(),
                snapshot.apply_latency.max_us,
                snapshot.apply_latency.count,
                snapshot.applied_sequence,
                snapshot.missed_periods,
                context.console.dropped.load(),
                context.console.coalesced.load(),
                rx_errors,
                accepted);
    for (unsigned i = 0; i < context.config.axes; ++i) {
        if (context.config.motion != MotionControlType::velocity_openloop) {
            std::printf("M%u I2C avg=%" PRIu64 " max=%" PRId64 " us reads=%" PRIu64
                        " failures=%" PRIu64 "\n",
                        i,
                        snapshot.reads[i].average_us(),
                        snapshot.reads[i].max_us,
                        snapshot.reads[i].count,
                        snapshot.failures[i]);
        }
    }
}

void receive_line(void *, char *line, int64_t received_us)
{
    auto& context = runtime();
    context.received_at_us = received_us;
    if (context.command.verbose != VerboseMode::nothing) {
        context.console.print(line);
    }
    context.command.run(line);
    const auto elapsed = esp_timer_get_time() - received_us;
    context.exchange->record_command(elapsed);
}

void transmit_reply(void *, SerialConsole::Kind kind)
{
    if (kind == SerialConsole::Kind::status) {
        print_status();
    } else if (kind == SerialConsole::Kind::diagnostics) {
        print_diagnostics();
    }
}

} // namespace

bool start_command_console(const ExampleConfig& config, RuntimeExchange& exchange)
{
    auto& context = runtime();
    context.config = config;
    context.exchange = &exchange;
    context.command.decimal_places = 6;
    context.command.add('T', on_target, "M0 target; R shows units and measurements");
    if (config.axes == 2) {
        context.command.add('U', on_target1, "M1 target");
    }
    context.command.add('D', on_diagnostics, "timing stats; D0 resets");
    context.command.add('R', on_status, "targets and measurements");
    if (config.async_console) {
        context.command.com_port = &context.console;
        return context.console.start(nullptr, receive_line, transmit_reply);
    }
    return true;
}

void service_command_console()
{
    auto& context = runtime();
    const auto started = esp_timer_get_time();
    context.received_at_us = started;
    context.command.run();
    context.exchange->record_command(esp_timer_get_time() - started);
}
} // namespace foc::detail
