#include "foc/app.hpp"

// 位置误差直接产生 Iq 目标. Learning reference: DengFOC 第九章力位模式.
extern "C" void app_main(void) {
    constexpr foc::Example example {"09_position_torque", foc::Mode::position_torque, 1, foc::Modulation::sine};
    foc::run_example(example);
}
