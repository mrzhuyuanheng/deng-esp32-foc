#include "backend.hpp"
#include "sdkconfig.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include <algorithm>
#include <cmath>

namespace foc::idf {
bool Gate::init(const Board& b) {
    pin_ = b.shared_enable; active_high_ = b.enable_active_high;
    gpio_set_level(static_cast<gpio_num_t>(pin_), !active_high_);
    gpio_config_t c = {};
    c.pin_bit_mask = 1ULL << pin_; c.mode = GPIO_MODE_OUTPUT;
    if (gpio_config(&c) != ESP_OK) return false;
    off();
    // Both bridges share the gate: give unused PWM pins a defined inactive level.
    for (const auto& a : b.axes) for (int pin : a.pwm) {
        gpio_set_level(static_cast<gpio_num_t>(pin), 0);
        c.pin_bit_mask = 1ULL << pin;
        if (gpio_config(&c) != ESP_OK) return false;
    }
    return true;
}
uint32_t Gate::epoch() {
    portENTER_CRITICAL(&mux_); auto e = epoch_; portEXIT_CRITICAL(&mux_); return e;
}
bool Gate::arm(uint32_t expected) {
    portENTER_CRITICAL(&mux_);
    bool ok = expected == epoch_;
    if (ok) { gpio_set_level(static_cast<gpio_num_t>(pin_), active_high_); enabled_ = true; }
    portEXIT_CRITICAL(&mux_); return ok;
}
void Gate::off() {
    portENTER_CRITICAL(&mux_);
    if (pin_ >= 0) gpio_set_level(static_cast<gpio_num_t>(pin_), !active_high_);
    enabled_ = false;
    portEXIT_CRITICAL(&mux_);
}
void Gate::emergency_stop() {
    portENTER_CRITICAL(&mux_);
    ++epoch_;
    if (pin_ >= 0) gpio_set_level(static_cast<gpio_num_t>(pin_), !active_high_);
    enabled_ = false;
    portEXIT_CRITICAL(&mux_);
}
bool Gate::enabled() {
    portENTER_CRITICAL(&mux_); bool e = enabled_; portEXIT_CRITICAL(&mux_); return e;
}

bool CheckedAS5600::read(uint8_t reg, uint8_t* out, size_t length) {
    return dev_ && i2c_master_transmit_receive(dev_, &reg, 1, out, length, 5) == ESP_OK;
}
bool CheckedAS5600::begin(const AxisPins& pins) {
    i2c_master_bus_config_t bus = {};
    bus.i2c_port = pins.i2c_port;
    bus.sda_io_num = static_cast<gpio_num_t>(pins.sda);
    bus.scl_io_num = static_cast<gpio_num_t>(pins.scl);
    bus.clk_source = I2C_CLK_SRC_DEFAULT;
    bus.glitch_ignore_cnt = 7;
    bus.flags.enable_internal_pullup = true;
    if (i2c_new_master_bus(&bus, &bus_) != ESP_OK) return false;
    i2c_device_config_t dev = {};
    dev.dev_addr_length = I2C_ADDR_BIT_LEN_7; dev.device_address = 0x36; dev.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(bus_, &dev, &dev_) != ESP_OK) return false;
    uint8_t status = 0;
    // MD=1, ML=0, MH=0; magnet centering is checked before enabling a motor.
    if (!read(0x0B, &status, 1) || (status & 0x38) != 0x20) return false;
    healthy_ = true;
    Sensor::init();
    return healthy_;
}
bool CheckedAS5600::verify_magnet() {
    uint8_t status = 0;
    if (!healthy_ || !read(0x0B, &status, 1) || (status & 0x38) != 0x20) {
        healthy_ = false;
        gate_.off();
    }
    return healthy_;
}
float CheckedAS5600::getSensorAngle() {
    if (!healthy_) return last_angle_;
    uint8_t raw[2] = {};
    if (!read(0x0C, raw, 2)) { healthy_ = false; gate_.off(); return last_angle_; }
    if (++reads_ % 100 == 0 && !verify_magnet()) return last_angle_;
    last_angle_ = static_cast<float>(((raw[0] & 15) << 8) | raw[1]) * (6.28318530718f / 4096.0f);
    return last_angle_;
}

bool Backend::init() {
    const auto& b = board();
    if (example_.axes < 1 || example_.axes > b.axes.size()) return false;
    if (CONFIG_FOC_OUTPUT_MV > CONFIG_FOC_BUS_MV / 2 || CONFIG_FOC_ALIGN_MV > CONFIG_FOC_OUTPUT_MV) return false;
    gate_.off();
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i]; const auto& p = b.axes[i];
        a.driver = std::make_unique<BLDCDriver3PWM>(p.pwm[0], p.pwm[1], p.pwm[2]);
        a.driver->voltage_power_supply = CONFIG_FOC_BUS_MV / 1000.0f;
        // Driver voltage_limit is a phase clamp, not the motor q-axis limit.
        a.driver->voltage_limit = a.driver->voltage_power_supply;
        // esp_simplefoc 1.4.2 actually uses its fixed 20 kHz MCPWM constant.
        if (!a.driver->init(static_cast<int>(i))) return false;
        a.driver->disable();
        if (uses_sensor(example_.mode)) {
            a.sensor = std::make_unique<CheckedAS5600>(gate_);
            if (!a.sensor->begin(p)) return false;
        }
        a.motor = std::make_unique<BLDCMotor>(i == 0 ? CONFIG_FOC_POLE_PAIRS_M0 : CONFIG_FOC_POLE_PAIRS_M1);
        auto& m = *a.motor;
        m.linkDriver(a.driver.get());
        if (a.sensor) m.linkSensor(a.sensor.get());
        m.voltage_limit = CONFIG_FOC_OUTPUT_MV / 1000.0f;
        m.voltage_sensor_align = CONFIG_FOC_ALIGN_MV / 1000.0f;
        m.current_limit = CONFIG_FOC_CURRENT_MA / 1000.0f;
        m.velocity_limit = CONFIG_FOC_SPEED_LIMIT;
        m.foc_modulation = example_.modulation == Modulation::space_vector ? FOCModulationType::SpaceVectorPWM : FOCModulationType::SinePWM;
        m.torque_controller = uses_current(example_.mode) ? TorqueControlType::foc_current : TorqueControlType::voltage;
        switch (example_.mode) {
        case Mode::open_velocity: m.controller = MotionControlType::velocity_openloop; break;
        case Mode::velocity_voltage: case Mode::velocity_current: m.controller = MotionControlType::velocity; break;
        case Mode::position_current: m.controller = MotionControlType::angle; break;
        default: m.controller = MotionControlType::torque; break;
        }
        m.PID_velocity.P = CONFIG_FOC_VELOCITY_P_MILLI / 1000.0f;
        m.PID_velocity.I = CONFIG_FOC_VELOCITY_I_MILLI / 1000.0f;
        m.PID_velocity.D = 0;
        m.LPF_velocity.Tf = 0.01f;
        m.P_angle.P = CONFIG_FOC_POSITION_P_MILLI / 1000.0f;
        m.PID_current_q.P = m.PID_current_d.P = CONFIG_FOC_CURRENT_P_MILLI / 1000.0f;
        m.PID_current_q.I = m.PID_current_d.I = CONFIG_FOC_CURRENT_I_MILLI / 1000.0f;
        m.PID_current_q.D = m.PID_current_d.D = 0;
        m.LPF_current_q.Tf = m.LPF_current_d.Tf = 0.002f;
        if (uses_current(example_.mode)) {
            a.current = std::make_unique<InlineCurrentSense>(CONFIG_FOC_SHUNT_MOHM / 1000.0f,
                static_cast<float>(CONFIG_FOC_CURRENT_GAIN), p.current_adc[0], p.current_adc[1]);
            a.current->linkDriver(a.driver.get());
            if (!a.current->init()) return false;
            // The INA240 output should be biased near mid-supply at zero current.
            if (a.current->offset_ia < 0.3f || a.current->offset_ia > 3.0f ||
                a.current->offset_ib < 0.3f || a.current->offset_ib > 3.0f) return false;
            m.linkCurrentSense(a.current.get());
        }
        if (!m.init()) return false;
        m.disable();
    }
    sample_idle();
    return true;
}
bool Backend::start() {
    if (example_.mode == Mode::diagnostics) return false;
    for (unsigned i = 0; i < example_.axes; ++i) {
        if (axes_[i].sensor) {
            if (!axes_[i].sensor->verify_magnet()) return false;
            axes_[i].sensor->update();
            if (!axes_[i].sensor->healthy()) return false;
        }
    }
    if (!gate_.arm(expected_epoch_)) return false;
    // M_EN enables the 10 V gate-driver regulator, not a direct bridge shutdown pin.
    vTaskDelay(pdMS_TO_TICKS(20));
    if (!gate_.enabled()) return false;
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i]; a.motor->enable();
        if (!a.aligned && uses_sensor(example_.mode)) {
            if (!a.motor->initFOC() || !a.sensor->healthy() || !gate_.enabled()) { stop(); return false; }
            a.aligned = true;
        }
        a.motor->disable();
    }
    if (!gate_.enabled()) return false;
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i];
        a.motor->enable();
        if (a.sensor) { a.sensor->update(); a.motor->shaft_angle = a.motor->shaftAngle(); }
    }
    started_us_ = esp_timer_get_time();
    return true;
}
void Backend::stop() {
    gate_.off();
    for (auto& a : axes_) if (a.motor) a.motor->disable();
}
float Backend::initial_target(unsigned i) const {
    return position_mode(example_.mode) ? axes_[i].motor->shaft_angle : 0;
}
bool Backend::refresh(unsigned i, bool currents) {
    auto& a = axes_[i]; auto& s = a.sample;
    if (a.sensor) {
        s.sensor_ok = a.sensor->healthy();
        s.angle = a.motor->shaft_angle; s.velocity = a.motor->shaft_velocity;
        if (!s.sensor_ok) return false;
    }
    if (a.current && currents) {
        auto phase = a.current->getPhaseCurrents(); s.ia = phase.a; s.ib = phase.b;
        s.iq = a.motor->current.q; s.id = a.motor->current.d;
        if (!std::isfinite(s.ia) || !std::isfinite(s.ib)) return false;
        // Software trip only. This is not hardware cycle-by-cycle overcurrent protection.
        float trip = std::max(1.0f, 2.0f * CONFIG_FOC_CURRENT_MA / 1000.0f);
        if (std::fabs(s.ia) > trip || std::fabs(s.ib) > trip) return false;
    }
    return true;
}
bool Backend::step(const float* targets) {
    if (!gate_.enabled()) return false;
    if (example_.mode == Mode::open_velocity && esp_timer_get_time() - started_us_ > CONFIG_FOC_OPENLOOP_TIMEOUT_MS * 1000LL) return false;
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i]; auto& m = *a.motor;
        m.loopFOC();
        if (a.sensor && !a.sensor->healthy()) return false;
        float target = targets[i];
        if (example_.mode == Mode::position_voltage || example_.mode == Mode::position_torque) {
            float bound = example_.mode == Mode::position_voltage ? m.voltage_limit : m.current_limit;
            target = std::clamp((target - m.shaft_angle) * CONFIG_FOC_POSITION_P_MILLI / 1000.0f, -bound, bound);
        }
        m.move(target);
        if (!refresh(i, true)) return false;
    }
    return true;
}
void Backend::sample_idle() {
    for (unsigned i = 0; i < example_.axes; ++i) {
        auto& a = axes_[i];
        if (a.sensor && a.motor) {
            a.sensor->update(); a.motor->shaft_angle = a.sensor->getAngle();
            a.motor->shaft_velocity = a.sensor->getVelocity();
        }
        if (a.motor) refresh(i, true);
    }
}
float Backend::offset(unsigned i, bool b) const {
    auto* c = axes_[i].current.get();
    return c ? (b ? c->offset_ib : c->offset_ia) : 0;
}
}
