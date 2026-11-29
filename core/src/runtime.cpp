#include "runtime.hpp"
#include "common/foc_utils.h"
#include <cmath>
namespace { foc::Hardware* clock_source = nullptr; }
bool foc::detail::bind_clock(Hardware* h) {
    if (clock_source) return false;
    clock_source = h; return true;
}
void foc::detail::release_clock(Hardware* h) { if (clock_source == h) clock_source = nullptr; }
unsigned long _micros() { return clock_source ? static_cast<unsigned long>(clock_source->now_us() & 0xffffffffULL) : 0; }
void delayMicroseconds(unsigned int us) { if (clock_source) clock_source->sleep_us(us); }
void delay(unsigned long ms) { while (ms--) delayMicroseconds(1000); }
void _delay(unsigned long ms) { delay(ms); }
float _sin(float a) { return std::sin(a); }
float _cos(float a) { return std::cos(a); }
void _sincos(float a, float* s, float* c) { *s=std::sin(a); *c=std::cos(a); }
float _atan2(float y,float x) { return std::atan2(y,x); }
float _sqrtApprox(float x) { return std::sqrt(x); }
float _normalizeAngle(float a) { float v=std::fmod(a,_2PI); return v<0 ? v+_2PI : v; }
float _electricalAngle(float a,int pp) { return a*pp; }
