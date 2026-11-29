#include "foc/app.hpp"

// 单电机 SVPWM 电流力矩. Learning reference: DengFOC 第十一章单电机扩展.
extern "C" void app_main(void) {
    constexpr foc::Example example {"11_svpwm_current", foc::Mode::torque_current, 1, foc::Modulation::space_vector};
    foc::run_example(example);
}
