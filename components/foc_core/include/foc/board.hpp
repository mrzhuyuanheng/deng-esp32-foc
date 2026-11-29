#pragma once
#include <array>
namespace foc {
struct AxisPins {
    std::array<int, 3> pwm;
    int i2c_port, sda, scl, encoder_cs;
    std::array<int, 2> current_adc;
};
struct Board {
    const char* name;
    const char* target;
    int shared_enable;
    bool enable_active_high;
    std::array<AxisPins, 2> axes;
    int bus_voltage_adc;
    float bus_voltage_divider;
    float shunt_ohms;
    float current_gain;
    int rgb, uart_tx, uart_rx;
};
// Each board component implements this single platform-independent descriptor.
const Board& board();
}
