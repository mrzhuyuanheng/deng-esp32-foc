#include "fault_reason.hpp"
#include <cassert>
#include <cstring>

int main()
{
    assert(std::strcmp(foc::fault_reason_text(foc::FaultReason::gate_disabled),
                       "gate disabled") == 0);
    assert(std::strcmp(foc::fault_reason_text(foc::FaultReason::sensor_unhealthy),
                       "sensor unhealthy") == 0);
    assert(std::strcmp(foc::fault_reason_text(foc::FaultReason::current_nonfinite),
                       "current nonfinite") == 0);
    assert(std::strcmp(foc::fault_reason_text(foc::FaultReason::overcurrent),
                       "overcurrent") == 0);
    assert(std::strcmp(foc::fault_reason_text(foc::FaultReason::openloop_timeout),
                       "open-loop timeout") == 0);
    assert(std::strcmp(foc::fault_reason_text(foc::FaultReason::none), "none") == 0);
    assert(std::strcmp(foc::fault_reason_text(foc::FaultReason::calibration_failed),
                       "calibration failed") == 0);
    return 0;
}
