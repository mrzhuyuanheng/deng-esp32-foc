#include "bsp/config.h"
#include <cassert>
#include <cmath>

int main() {
    const auto& b = *bsp_board_get_config();
    assert(b.shared_enable == 12 && b.axes[0].pwm[0] == 32 && b.axes[1].pwm[2] == 14);
    assert(b.axes[0].sda == 19 && b.axes[0].scl == 18 && b.axes[1].sda == 23 && b.axes[1].scl == 5);
    assert(b.axes[0].current_adc[0] == 39 && b.axes[0].current_adc[1] == 36);
    assert(b.axes[1].current_adc[0] == 35 && b.axes[1].current_adc[1] == 34);
    assert(std::fabs(b.shunt_ohms - 0.01f) < 1e-6f && b.bus_voltage_adc == 13);
    assert(b.current_gain == 50);
}
