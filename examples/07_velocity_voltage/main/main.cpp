#include "foc/app.hpp"

// 速度闭环，输出 q 轴电压. Learning reference: DengFOC 第七章.
extern "C" void app_main(void) {
    constexpr foc::Example example {"07_velocity_voltage", foc::Mode::velocity_voltage, 1, foc::Modulation::sine};
    foc::run_example(example);
}
