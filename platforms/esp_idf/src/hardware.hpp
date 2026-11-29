#pragma once
#include "foc/hal.hpp"
#include "foc/idf_board.hpp"
#include "driver/i2c_master.h"
#include "driver/mcpwm_prelude.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "freertos/FreeRTOS.h"
namespace foc::idf {
class Hardware final : public foc::Hardware {
public:
    bool initialize(HardwareNeeds) override;
    bool write_pwm(unsigned,Duty3) override;
    bool read_encoder(unsigned,float&,bool) override;
    bool read_current_volts(unsigned,std::array<float,2>&) override;
    uint64_t now_us() const override;
    void sleep_us(uint32_t) override;
    uint32_t stop_generation() const override;
    bool enable_gate(uint32_t) override;
    void disable_gate() override;
    bool gate_enabled() const override;
    void emergency_stop() override;
private:
    HardwareNeeds needs_{};
    bool attempted_=false,ready_=false,enabled_=false;
    uint32_t epoch_=0;
    mutable portMUX_TYPE mux_=portMUX_INITIALIZER_UNLOCKED;
    mcpwm_timer_handle_t timers_[2]{};
    mcpwm_cmpr_handle_t compares_[2][3]{};
    mcpwm_gen_handle_t generators_[2][3]{};
    i2c_master_bus_handle_t buses_[2]{};
    i2c_master_dev_handle_t encoders_[2]{};
    adc_oneshot_unit_handle_t adc_=nullptr;
    adc_cali_handle_t cal_=nullptr;
    adc_channel_t channels_[2][2]{};
};
}
