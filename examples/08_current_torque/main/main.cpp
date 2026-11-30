#include "foc/app.hpp"

// dq 电流闭环，目标为 Iq. Learning reference: DengFOC 第八章.
extern "C" void app_main(void) {
    constexpr foc::Example example {"08_current_torque", foc::Mode::torque_current, 1, foc::Modulation::sine};
    foc::run_example(example);
}
