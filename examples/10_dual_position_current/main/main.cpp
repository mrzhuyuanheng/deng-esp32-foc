#include "foc/app.hpp"

// 双电机位置—速度—电流控制. Learning reference: DengFOC 第十章.
extern "C" void app_main(void) {
    constexpr foc::Example example {"10_dual_position_current", foc::Mode::position_current, 2, foc::Modulation::sine};
    foc::run_example(example);
}
