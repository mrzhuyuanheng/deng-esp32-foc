#pragma once
#include "foc/types.hpp"
#include "foc/board.hpp"
#include "esp_simplefoc.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include <memory>

namespace foc::idf {
// Shared hardware gate, including emergency-stop handling during blocking calibration.
class Gate {
public:
    bool init(const Board&);
    uint32_t epoch();
    bool arm(uint32_t expected_epoch);
    void off();
    void emergency_stop();
    bool enabled();
private:
    int pin_ = -1;
    bool active_high_ = true, enabled_ = false;
    uint32_t epoch_ = 0;
    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

// Native IDF I2C adapter: propagates communication/magnet faults to the motor port.
// All transactions execute in task context, with a bounded timeout (never ISR context).
class CheckedAS5600 : public Sensor {
public:
    explicit CheckedAS5600(Gate& gate) : gate_(gate) {}
    bool begin(const AxisPins&);
    bool verify_magnet();
    float getSensorAngle() override;
    bool healthy() const { return healthy_; }
private:
    Gate& gate_;
    bool read(uint8_t reg, uint8_t* out, size_t length);
    i2c_master_bus_handle_t bus_ = nullptr;
    i2c_master_dev_handle_t dev_ = nullptr;
    float last_angle_ = 0;
    bool healthy_ = false;
    unsigned reads_ = 0;
};

class Backend : public MotorPort {
public:
    Backend(const Example& example, Gate& gate) : example_(example), gate_(gate) {}
    bool init();
    void arm_epoch(uint32_t epoch) { expected_epoch_ = epoch; }
    bool start() override;
    void stop() override;
    float initial_target(unsigned axis) const override;
    bool step(const float* targets) override;
    void sample_idle();
    const Sample& sample(unsigned axis) const { return axes_[axis].sample; }
    float offset(unsigned axis, bool b) const;
private:
    struct Axis {
        std::unique_ptr<BLDCDriver3PWM> driver;
        std::unique_ptr<CheckedAS5600> sensor;
        std::unique_ptr<InlineCurrentSense> current;
        std::unique_ptr<BLDCMotor> motor;
        Sample sample;
        bool aligned = false;
    };
    bool refresh(unsigned axis, bool currents);
    Example example_;
    Gate& gate_;
    Axis axes_[2];
    uint32_t expected_epoch_ = 0;
    int64_t started_us_ = 0;
};
}
