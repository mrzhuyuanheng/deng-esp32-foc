#include "foc/app.hpp"

// 板级检测：双 AS5600 与四路相电流，始终禁止功率输出. Learning reference: DengFOC 硬件预检.
extern "C" void app_main(void) {
    constexpr foc::Example example {"00_board_check", foc::Mode::diagnostics, 2, foc::Modulation::sine};
    foc::run_example(example);
}
