#include "runtime_state.hpp"
#include <cassert>

int main()
{
    foc::detail::RuntimeExchange exchange;
    assert(exchange.submit_target(0, 0.01f, 100));
    assert(exchange.submit_target(1, -0.02f, 200));
    assert(exchange.submit_target(0, 0.03f, 300));
    const auto targets = exchange.consume_targets();
    assert(targets.values[0] == 0.03f && targets.values[1] == -0.02f);
    assert(targets.sequence == 3 && targets.received_us == 300);
    assert(exchange.target(0) == 0.03f);
    exchange.record_command(42);
    exchange.request_reset();
    assert(exchange.consume_targets().reset_diagnostics);
    assert(!exchange.consume_targets().reset_diagnostics);
    assert(exchange.consume_targets().sequence == 3);
    assert(exchange.diagnostics().commands.count == 0);
    foc::detail::Snapshot snapshot;
    snapshot.gate = true;
    snapshot.applied_sequence = 3;
    snapshot.axes[0].target = 0.03f;
    exchange.publish(snapshot);
    snapshot.axes[0].target = 99;
    assert(exchange.snapshot().axes[0].target == 0.03f); // 发布的是值拷贝。
    assert(exchange.diagnostics().accepted == 3);
    exchange.stop_accepting();
    assert(!exchange.submit_target(0, 1, 400));
    assert(exchange.target(0) == 0.03f && exchange.consume_targets().sequence == 3);
    assert(!exchange.submit_target(BSP_MOTOR_AXIS_COUNT, 1, 500));
}
