#include "foc/app.hpp"

// 位置—速度—电流级联控制. Learning reference: DengFOC 第九章默认模式.
extern "C" void app_main(void) {
    constexpr foc::Example example {"09_position_current", foc::Mode::position_current, 1, foc::Modulation::sine};
    foc::run_example(example);
}
