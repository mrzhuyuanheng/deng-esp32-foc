#include "session.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cerrno>

namespace foc {
Command parse_command(const char *line)
{
    if (!line) {
        return {};
    }
    char op[16] = {}, arg[32] = {}, extra[2] = {};
    unsigned axis = 0;
    if (std::sscanf(line, " %15s", op) != 1) {
        return {};
    }
    if (!std::strcmp(op, "target")) {
        // 轴编号按文本校验，避免负数、分数或前导零被宽松解析成合法轴。
        char axis_text[8] = {};
        if (std::sscanf(line, " %15s %7s %31s %1s", op, axis_text, arg, extra) != 3) {
            return {};
        }
        if (std::strcmp(axis_text, "0") && std::strcmp(axis_text, "1")) {
            return {};
        }
        axis = static_cast<unsigned>(axis_text[0] - '0');
        char *end = nullptr;
        errno = 0;
        float v = std::strtof(arg, &end);
        if (errno == ERANGE || end == arg || *end || !std::isfinite(v)) {
            return {};
        }
        return {CommandKind::target, axis, v};
    }
    if (std::sscanf(line, " %15s %1s", op, extra) != 1) {
        return {};
    }
    if (!std::strcmp(op, "start")) {
        return {CommandKind::start};
    }
    if (!std::strcmp(op, "stop")) {
        return {CommandKind::stop};
    }
    if (!std::strcmp(op, "status")) {
        return {CommandKind::status};
    }
    if (!std::strcmp(op, "help")) {
        return {CommandKind::help};
    }
    return {};
}

bool target_valid(const Example& e, const Limits& l, unsigned axis, float value)
{
    if (e.axes < 1 || e.axes > kMaxAxes || axis >= e.axes || !std::isfinite(value)) {
        return false;
    }
    if (e.mode == Mode::diagnostics) {
        return false;
    }
    float max = position_mode(e.mode)            ? l.position
                : e.mode == Mode::torque_current ? l.current
                                                 : l.speed;
    return std::isfinite(max) && max > 0 && std::fabs(value) <= max;
}

const char *target_unit(Mode m)
{
    return position_mode(m) ? "rad" : m == Mode::torque_current ? "A" : "rad/s";
}

Session::Session(Example e, Limits l, MotorPort& p) : example_(e), limits_(l), port_(p) {}

const char *Session::command(const Command& c)
{
    switch (c.kind) {
    case CommandKind::stop:
        port_.stop();
        targets_[0] = targets_[1] = 0;
        if (state_ != State::fault) {
            state_ = State::ready;
        }
        return "stopped (shared gate disabled)";
    case CommandKind::start:
        // 重复start不再次校准；fault只能通过应用重启恢复。
        if (example_.mode == Mode::diagnostics) {
            return "diagnostics never enables the gate";
        }
        if (state_ == State::fault) {
            return "fault latched; inspect hardware then reset board";
        }
        if (state_ == State::running) {
            return "already running";
        }
        if (!port_.start()) {
            trip();
            return "start/calibration failed; gate disabled";
        }
        // 位置模式从当前位置开始，避免启动时主动跳回绝对零点。
        for (unsigned i = 0; i < example_.axes; ++i) {
            targets_[i] = port_.initial_target(i);
        }
        state_ = State::running;
        return "running; set target <axis> <value>";
    case CommandKind::target:
        if (state_ != State::running) {
            return "start first";
        }
        if (!target_valid(example_, limits_, c.axis, c.value)) {
            return "target rejected: axis/value/limit";
        }
        targets_[c.axis] = c.value;
        return "target accepted";
    default:
        return "help | status | start | stop | target <0|1> <value>";
    }
}

void Session::trip()
{
    port_.stop();
    targets_[0] = targets_[1] = 0;
    state_ = State::fault;
}

void Session::step()
{
    if (state_ == State::running && !port_.step(targets_)) {
        trip();
    }
}
} // namespace foc
