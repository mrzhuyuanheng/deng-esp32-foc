#include "foc/app.hpp"

// 速度—电流级联控制. Learning reference: DengFOC 第九章速度模式.
extern "C" void app_main(void) {
    constexpr foc::Example example {"09_velocity_current", foc::Mode::velocity_current, 1, foc::Modulation::sine};
    foc::run_example(example);
}
