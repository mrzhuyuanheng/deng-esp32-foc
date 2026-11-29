#pragma once
#include <array>
#include <cstdint>
namespace foc {
struct HardwareNeeds { unsigned axes; bool encoder; bool current; };
struct Duty3 { float a, b, c; }; // normalized 0..1, phase order A/B/C
// SI units; no pins, vendor handles, SDK types, or scheduling policy in this contract.
// All methods run in one control context except emergency_stop/stop_generation/gate_enabled.
class Hardware {
public:
    virtual ~Hardware() = default;
    virtual bool initialize(HardwareNeeds) = 0; // must leave the power gate OFF
    virtual bool write_pwm(unsigned axis, Duty3) = 0;
    virtual bool read_encoder(unsigned axis, float& single_turn_radians, bool check_magnet) = 0;
    virtual bool read_current_volts(unsigned axis, std::array<float,2>& volts) = 0;
    virtual uint64_t now_us() const = 0; // monotonic, microsecond resolution
    virtual void sleep_us(uint32_t us) = 0; // initialization/alignment only
    virtual uint32_t stop_generation() const = 0;
    virtual bool enable_gate(uint32_t expected_generation) = 0; // atomic compare+enable
    virtual void disable_gate() = 0;
    virtual bool gate_enabled() const = 0;
    virtual void emergency_stop() = 0; // atomically advance generation and cut gate
};
}
