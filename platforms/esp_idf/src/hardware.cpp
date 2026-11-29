#include "hardware.hpp"
#include "driver/gpio.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "freertos/task.h"
#include <cmath>
namespace foc::idf {
// 10 MHz / 500 ticks = 20 kHz edge-aligned PWM. Compare updates latch at timer zero.
static constexpr unsigned period=500;
bool Hardware::initialize(HardwareNeeds n) {
    if(attempted_ || n.axes<1 || n.axes>2) return false;
    attempted_=true; needs_=n;
    const auto& b=board();
    gpio_set_level(static_cast<gpio_num_t>(b.shared_enable), !b.enable_active_high);
    gpio_config_t gc{}; gc.mode=GPIO_MODE_OUTPUT; gc.pin_bit_mask=1ULL<<b.shared_enable;
    if(gpio_config(&gc)!=ESP_OK) return false;
    disable_gate();
    for(const auto& a:b.axes) for(int pin:a.pwm) {
        gpio_set_level(static_cast<gpio_num_t>(pin),0); gc.pin_bit_mask=1ULL<<pin;
        if(gpio_config(&gc)!=ESP_OK) return false;
    }
    if(n.current) {
        adc_oneshot_unit_init_cfg_t ac{}; ac.unit_id=ADC_UNIT_1;
        if(adc_oneshot_new_unit(&ac,&adc_)!=ESP_OK) return false;
        adc_cali_line_fitting_config_t cc{}; cc.unit_id=ADC_UNIT_1; cc.atten=ADC_ATTEN_DB_12;
        cc.bitwidth=ADC_BITWIDTH_DEFAULT; cc.default_vref=1100;
        if(adc_cali_create_scheme_line_fitting(&cc,&cal_)!=ESP_OK) return false;
    }
    for(unsigned a=0;a<n.axes;++a) {
        const auto& pins=b.axes[a];
        mcpwm_timer_config_t tc{}; tc.group_id=a; tc.clk_src=MCPWM_TIMER_CLK_SRC_DEFAULT;
        tc.resolution_hz=10000000; tc.period_ticks=period; tc.count_mode=MCPWM_TIMER_COUNT_MODE_UP;
        if(mcpwm_new_timer(&tc,&timers_[a])!=ESP_OK) return false;
        for(unsigned p=0;p<3;++p) {
            mcpwm_oper_handle_t op=nullptr;
            mcpwm_operator_config_t oc{}; oc.group_id=a;
            if(mcpwm_new_operator(&oc,&op)!=ESP_OK || mcpwm_operator_connect_timer(op,timers_[a])!=ESP_OK) return false;
            mcpwm_comparator_config_t cc{}; cc.flags.update_cmp_on_tez=true;
            if(mcpwm_new_comparator(op,&cc,&compares_[a][p])!=ESP_OK) return false;
            if(mcpwm_comparator_set_compare_value(compares_[a][p],0)!=ESP_OK) return false;
            mcpwm_gen_handle_t gen=nullptr;
            mcpwm_generator_config_t g{}; g.gen_gpio_num=pins.pwm[p];
            if(mcpwm_new_generator(op,&g,&gen)!=ESP_OK) return false;
            generators_[a][p]=gen;
            if(mcpwm_generator_set_force_level(gen,0,true)!=ESP_OK) return false;
            if(mcpwm_generator_set_action_on_timer_event(gen,MCPWM_GEN_TIMER_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP,MCPWM_TIMER_EVENT_EMPTY,MCPWM_GEN_ACTION_HIGH))!=ESP_OK) return false;
            if(mcpwm_generator_set_action_on_compare_event(gen,MCPWM_GEN_COMPARE_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP,compares_[a][p],MCPWM_GEN_ACTION_LOW))!=ESP_OK) return false;
        }
        if(mcpwm_timer_enable(timers_[a])!=ESP_OK || mcpwm_timer_start_stop(timers_[a],MCPWM_TIMER_START_NO_STOP)!=ESP_OK) return false;
        if(n.encoder) {
            i2c_master_bus_config_t bc{}; bc.i2c_port=pins.i2c_port;
            bc.sda_io_num=static_cast<gpio_num_t>(pins.sda);bc.scl_io_num=static_cast<gpio_num_t>(pins.scl);
            bc.clk_source=I2C_CLK_SRC_DEFAULT;bc.glitch_ignore_cnt=7;bc.flags.enable_internal_pullup=true;
            if(i2c_new_master_bus(&bc,&buses_[a])!=ESP_OK) return false;
            i2c_device_config_t dc{};dc.dev_addr_length=I2C_ADDR_BIT_LEN_7;dc.device_address=0x36;dc.scl_speed_hz=400000;
            if(i2c_master_bus_add_device(buses_[a],&dc,&encoders_[a])!=ESP_OK) return false;
        }
        if(n.current) for(unsigned p=0;p<2;++p) {
            adc_unit_t unit;
            if(adc_oneshot_io_to_channel(pins.current_adc[p],&unit,&channels_[a][p])!=ESP_OK || unit!=ADC_UNIT_1) return false;
            adc_oneshot_chan_cfg_t cc{}; cc.atten=ADC_ATTEN_DB_12;cc.bitwidth=ADC_BITWIDTH_DEFAULT;
            if(adc_oneshot_config_channel(adc_,channels_[a][p],&cc)!=ESP_OK) return false;
        }
    }
    ready_=true; return true;
}
bool Hardware::write_pwm(unsigned a,Duty3 d) {
    if(!ready_ || a>=needs_.axes) return false;
    float v[3]={d.a,d.b,d.c};
    for(unsigned p=0;p<3;++p) {
        if(!std::isfinite(v[p]) || v[p]<0 || v[p]>1) return false;
        if(mcpwm_comparator_set_compare_value(compares_[a][p],static_cast<unsigned>(v[p]*period))!=ESP_OK) return false;
        // Explicit endpoints avoid timer-zero/compare-zero action priority ambiguity.
        int force=v[p]==0 ? 0 : v[p]==1 ? 1 : -1;
        if(mcpwm_generator_set_force_level(generators_[a][p],force,true)!=ESP_OK) return false;
    }
    return true;
}
bool Hardware::read_encoder(unsigned a,float& radians,bool magnet) {
    if(a>=needs_.axes || !encoders_[a]) return false;
    uint8_t reg=0x0B,raw[2]{};
    if(magnet && (i2c_master_transmit_receive(encoders_[a],&reg,1,raw,1,5)!=ESP_OK || (raw[0]&0x38)!=0x20)) return false;
    reg=0x0C;
    if(i2c_master_transmit_receive(encoders_[a],&reg,1,raw,2,5)!=ESP_OK) return false;
    radians=(((raw[0]&15)<<8)|raw[1])*(6.28318530718f/4096.0f); return true;
}
bool Hardware::read_current_volts(unsigned a,std::array<float,2>& v) {
    if(a>=needs_.axes || !adc_ || !cal_) return false;
    for(unsigned p=0;p<2;++p) {
        int raw=0,mv=0;
        if(adc_oneshot_read(adc_,channels_[a][p],&raw)!=ESP_OK || adc_cali_raw_to_voltage(cal_,raw,&mv)!=ESP_OK) return false;
        v[p]=mv/1000.0f;
    }
    return true;
}
uint64_t Hardware::now_us() const { return esp_timer_get_time(); }
void Hardware::sleep_us(uint32_t us) {
    const auto ticks=pdMS_TO_TICKS(us/1000);
    if(ticks) vTaskDelay(ticks);
    const auto rem=us-ticks*portTICK_PERIOD_MS*1000;
    if(rem) esp_rom_delay_us(rem);
}
uint32_t Hardware::stop_generation() const { portENTER_CRITICAL(&mux_);auto v=epoch_;portEXIT_CRITICAL(&mux_);return v; }
bool Hardware::gate_enabled() const { portENTER_CRITICAL(&mux_);auto v=enabled_;portEXIT_CRITICAL(&mux_);return v; }
bool Hardware::enable_gate(uint32_t e) {
    portENTER_CRITICAL(&mux_); bool ok=ready_ && e==epoch_;
    if(ok) { gpio_set_level(static_cast<gpio_num_t>(board().shared_enable),board().enable_active_high);enabled_=true; }
    portEXIT_CRITICAL(&mux_);return ok;
}
void Hardware::disable_gate() {
    portENTER_CRITICAL(&mux_);
    gpio_set_level(static_cast<gpio_num_t>(board().shared_enable),!board().enable_active_high);enabled_=false;
    portEXIT_CRITICAL(&mux_);
}
void Hardware::emergency_stop() {
    portENTER_CRITICAL(&mux_);++epoch_;
    gpio_set_level(static_cast<gpio_num_t>(board().shared_enable),!board().enable_active_high);enabled_=false;
    portEXIT_CRITICAL(&mux_);
}
}
