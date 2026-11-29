#include "foc/app.hpp"

// 单电机开环速度. Learning reference: DengFOC 第五章.
extern "C" void app_main(void) {
    constexpr foc::Example example {"05_openloop_velocity", foc::Mode::open_velocity, 1, foc::Modulation::sine};
    foc::run_example(example);
}
