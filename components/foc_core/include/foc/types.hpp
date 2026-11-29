#pragma once
#include <cstddef>
#include <cstdint>

namespace foc {
enum class Mode { diagnostics, open_velocity, position_voltage, velocity_voltage,
                  torque_current, velocity_current, position_current, position_torque };
enum class Modulation { sine, space_vector };
struct Example {
    const char* name;
    Mode mode;
    unsigned axes;
    Modulation modulation = Modulation::sine;
};
constexpr bool uses_sensor(Mode m) { return m != Mode::open_velocity; }
constexpr bool uses_current(Mode m) {
    return m == Mode::diagnostics || m == Mode::torque_current ||
           m == Mode::velocity_current || m == Mode::position_current || m == Mode::position_torque;
}
constexpr bool position_mode(Mode m) {
    return m == Mode::position_voltage || m == Mode::position_current || m == Mode::position_torque;
}
struct Limits { float speed = 10; float current = 0.3f; float position = 1000; };
struct Sample {
    float angle = 0, velocity = 0, iq = 0, id = 0, ia = 0, ib = 0;
    bool sensor_ok = false;
};
enum class CommandKind { invalid, start, stop, target, status, help };
struct Command { CommandKind kind = CommandKind::invalid; unsigned axis = 0; float value = 0; };
Command parse_command(const char* line);
// Returns false for non-finite values, invalid axes and out-of-range requests.
bool target_valid(const Example&, const Limits&, unsigned axis, float value);
const char* target_unit(Mode);

class MotorPort {
public:
    virtual ~MotorPort() = default;
    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual float initial_target(unsigned axis) const = 0;
    virtual bool step(const float* targets) = 0;
};
enum class State { ready, running, fault };
class Session {
public:
    Session(Example example, Limits limits, MotorPort& port);
    const char* command(const Command&);
    void step();
    void trip();
    State state() const { return state_; }
    float target(unsigned i) const { return i < 2 ? targets_[i] : 0; }
private:
    Example example_;
    Limits limits_;
    MotorPort& port_;
    State state_ = State::ready;
    float targets_[2] = {};
};
}
