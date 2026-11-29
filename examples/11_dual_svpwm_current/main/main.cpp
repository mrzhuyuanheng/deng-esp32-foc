#include "foc/app.hpp"

// 双电机 SVPWM 电流力矩. Learning reference: DengFOC 第十一章双电机示例；原目录重复 .ino 合并.
extern "C" void app_main(void) {
    constexpr foc::Example example {"11_dual_svpwm_current", foc::Mode::torque_current, 2, foc::Modulation::space_vector};
    foc::run_example(example);
}
