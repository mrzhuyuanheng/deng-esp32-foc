#include "as5600_sensor.hpp"
#include "bsp/esp-bsp.h"

namespace foc::idf {
namespace {
constexpr uint8_t kDeviceAddress = 0x36;
constexpr uint8_t kStatusRegister = 0x0B;
constexpr uint8_t kRawAngleRegister = 0x0C;
constexpr uint8_t kMagnetStatusMask = 0x38; // MD、ML、MH 三个磁场状态位。
constexpr uint8_t kMagnetPresent = 0x20;    // MD=1，ML=0，MH=0。
constexpr uint32_t kBusFrequencyHz = 400000;
constexpr int kReadTimeoutMs = 5;
constexpr unsigned kMagnetCheckInterval = 100;
constexpr float kRadiansPerCount = 6.28318530718f / 4096.0f;
} // namespace

bool CheckedAS5600::read(uint8_t reg, uint8_t *out, size_t length)
{
    return dev_ &&
           i2c_master_transmit_receive(dev_, &reg, 1, out, length, kReadTimeoutMs) == ESP_OK;
}

CheckedAS5600::~CheckedAS5600()
{
    if (dev_) {
        i2c_master_bus_rm_device(dev_);
    }
}

bool CheckedAS5600::begin(unsigned axis)
{
    if (bsp_i2c_init(axis) != ESP_OK) {
        return false;
    }
    i2c_device_config_t dev = {};
    dev.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev.device_address = kDeviceAddress;
    dev.scl_speed_hz = kBusFrequencyHz;
    if (i2c_master_bus_add_device(bsp_i2c_get_handle(axis), &dev, &dev_) != ESP_OK) {
        return false;
    }
    uint8_t status = 0;
    // 必须检测到磁铁，且磁场不能过强或过弱；上层使能电机之前还会复查。
    if (!read(kStatusRegister, &status, 1) || (status & kMagnetStatusMask) != kMagnetPresent) {
        return false;
    }
    healthy_ = true;
    Sensor::init();
    return healthy_;
}

bool CheckedAS5600::verify_magnet()
{
    uint8_t status = 0;
    if (!healthy_ || !read(kStatusRegister, &status, 1) ||
        (status & kMagnetStatusMask) != kMagnetPresent) {
        healthy_ = false;
        bsp_motor_gate_disable();
    }
    return healthy_;
}

float CheckedAS5600::getSensorAngle()
{
    if (!healthy_) {
        return last_angle_;
    }
    uint8_t raw[2] = {};
    if (!read(kRawAngleRegister, raw, 2)) {
        healthy_ = false;
        bsp_motor_gate_disable();
        return last_angle_;
    }
    if (++reads_ % kMagnetCheckInterval == 0 && !verify_magnet()) {
        return last_angle_;
    }
    last_angle_ = static_cast<float>(((raw[0] & 15) << 8) | raw[1]) * kRadiansPerCount;
    return last_angle_;
}

} // namespace foc::idf
