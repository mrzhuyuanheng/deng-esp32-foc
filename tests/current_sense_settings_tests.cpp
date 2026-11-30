#include "current_sense_settings.hpp"
#include <cassert>
#include <cmath>
#include <limits>

int main() {
    // Deliberately differs from DengFOC V4: catches hard-coded course defaults.
    bsp_board_config_t board{};
    board.shunt_ohms = 0.020f;
    board.current_gain = 100;
    const auto settings = foc::idf::current_sense_settings(board);
    assert(std::fabs(settings.shunt_ohms - EXPECT_SHUNT_OHMS) < 1e-7f);
    assert(std::fabs(settings.gain - EXPECT_GAIN) < 1e-6f);
    assert(settings.valid());

    // A missing/invalid board parameter must not silently yield a usable scale;
    // an explicit override can replace that parameter.
    board.shunt_ohms = std::numeric_limits<float>::quiet_NaN();
    assert(foc::idf::current_sense_settings(board).valid() == EXPECT_SHUNT_OVERRIDE);
    board.shunt_ohms = 0.020f;
    board.current_gain = 0;
    assert(foc::idf::current_sense_settings(board).valid() == EXPECT_GAIN_OVERRIDE);

    using foc::idf::CurrentSenseSettings;
    assert((!CurrentSenseSettings{0, 50}.valid()));
    assert((!CurrentSenseSettings{-0.01f, 50}.valid()));
    assert((!CurrentSenseSettings{0.01f, -1}.valid()));
    assert((!CurrentSenseSettings{0.01f, std::numeric_limits<float>::infinity()}.valid()));
}
