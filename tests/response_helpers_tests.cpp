#include "example_config.hpp"
#include "runtime_diagnostics.hpp"
#include <initializer_list>
#include <cassert>
#include <cmath>

int main()
{
    using foc::detail::parse_target;
    float value = 99;
    assert(parse_target("0.03\n", 0.3f, value) && std::fabs(value - 0.03f) < 1e-6f);
    assert(parse_target("-0.3\r\n", 0.3f, value) && value == -0.3f);
    for (const char *text : {"", "nan", "inf", "0.03junk", "0.31", "-0.31", "1e999"}) {
        value = 99;
        assert(!parse_target(text, 0.3f, value) && value == 99);
    }
    using foc::detail::missed_deadline;
    assert(!missed_deadline(100, 100, 1));
    assert(!missed_deadline(101, 100, 1));
    assert(missed_deadline(102, 100, 1));
    assert(!missed_deadline(0, 0xffffffffu, 1));
    assert(missed_deadline(1, 0xffffffffu, 1));
    assert(!missed_deadline(0xffffffffu, 0xffffffffu, 1));
}
