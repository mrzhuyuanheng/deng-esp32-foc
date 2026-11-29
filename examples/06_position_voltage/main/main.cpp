#include "foc/app.hpp"

// 位置误差直接产生 q 轴电压. Learning reference: DengFOC 第六章两种代码组织合并为一个功能示例.
extern "C" void app_main(void) {
    constexpr foc::Example example {"06_position_voltage", foc::Mode::position_voltage, 1, foc::Modulation::sine};
    foc::run_example(example);
}
