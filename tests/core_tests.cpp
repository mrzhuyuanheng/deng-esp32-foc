#include "foc/types.hpp"
#include "foc/idf_board.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

struct FakePort : foc::MotorPort {
    bool start_ok = true, step_ok = true;
    int starts = 0, stops = 0, steps = 0;
    float last[2] = {};
    bool start() override { ++starts; return start_ok; }
    void stop() override { ++stops; }
    float initial_target(unsigned i) const override { return 1.5f + i; }
    bool step(const float* p) override { ++steps; last[0] = p[0]; last[1] = p[1]; return step_ok; }
};
int main() {
    using namespace foc;
    assert(parse_command("start").kind == CommandKind::start);
    assert(parse_command(" stop \r").kind == CommandKind::stop);
    for (auto invalid : {"start junk", "target 0 nan", "target 0 inf", "target 0 1e99", "target -1 2",
                         "target 2 3", "target 0 3foo", "target 0 1 2", "target 0", "target 00 1", "garbage"})
        assert(parse_command(invalid).kind == CommandKind::invalid);
    auto c = parse_command("target 1 -0.25"); assert(c.axis == 1 && c.value == -0.25f);
    Limits l {10, 0.3f, 1000};
    Example current {"current", Mode::torque_current, 2};
    assert(target_valid(current, l, 1, -0.3f));
    assert(!target_valid(current, l, 0, 0.301f));
    assert(!target_valid(current, l, 2, 0));
    assert(!target_valid(current, l, 0, std::numeric_limits<float>::quiet_NaN()));
    FakePort p;
    Session s({"position", Mode::position_current, 2}, l, p);
    s.command({CommandKind::target, 0, 1}); assert(s.target(0) == 0);
    s.command({CommandKind::start}); assert(s.state() == State::running && p.starts == 1);
    assert(s.target(0) == 1.5f && s.target(1) == 2.5f); // no jump to absolute zero
    s.command({CommandKind::start}); assert(p.starts == 1);
    s.command({CommandKind::target, 1, 3}); s.step(); assert(p.last[1] == 3 && p.last[0] == 1.5f);
    s.command({CommandKind::stop}); assert(s.state() == State::ready && s.target(1) == 0);
    s.command({CommandKind::start}); p.step_ok = false; s.step(); assert(s.state() == State::fault);
    int count = p.starts; s.command({CommandKind::start}); assert(p.starts == count);
    s.command({CommandKind::stop}); assert(s.state() == State::fault);
    FakePort q; q.start_ok = false;
    Session failed(current, l, q); failed.command({CommandKind::start}); assert(failed.state() == State::fault && q.stops == 1);
    Session diag({"diag", Mode::diagnostics, 2}, l, q); diag.command({CommandKind::start}); assert(q.starts == 1);
    const auto& b = board();
    assert(b.shared_enable == 12 && b.axes[0].pwm[0] == 32 && b.axes[1].pwm[2] == 14);
    assert(b.axes[0].sda == 19 && b.axes[0].scl == 18 && b.axes[1].sda == 23 && b.axes[1].scl == 5);
    assert(b.axes[0].current_adc[0] == 39 && b.axes[0].current_adc[1] == 36);
    assert(b.axes[1].current_adc[0] == 35 && b.axes[1].current_adc[1] == 34);
    assert(std::fabs(b.shunt_ohms - 0.01f) < 1e-6f && b.bus_voltage_adc == 13);
    std::puts("PASS: command validation, limits, lifecycle, fault latching, independent axes, V4 pin map");
}
