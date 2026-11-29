#pragma once
#include <array>
#include <cstdint>
namespace foc {
struct Calibration {
    bool sensor_known = false;
    int direction = 1;
    float electrical_zero = 0;
    bool current_alignment_known = false; // only after independently verifying phase order/polarity
};
struct Config {
    float bus_voltage = 12, voltage_limit = 1, alignment_voltage = 1;
    float current_limit = 0.3f, velocity_limit = 10;
    float shunt_ohms = 0.01f, amplifier_gain = 50;
    float current_p = 0.5f, current_i = 10;
    float velocity_p = 0.05f, velocity_i = 0.5f, position_p = 2;
    std::array<int,2> pole_pairs {7,7};
    std::array<Calibration,2> calibration {};
    uint32_t openloop_timeout_ms = 10000;
    uint32_t max_step_gap_us = 5000;
};
bool valid_config(const Config&, unsigned axes);
}
