#pragma once
#include "foc/hal.hpp"
namespace foc::detail {
bool bind_clock(Hardware*);
void release_clock(Hardware*);
}
