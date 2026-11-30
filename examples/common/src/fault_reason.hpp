#pragma once

namespace foc {

enum class FaultReason
{
    none,
    gate_disabled,
    sensor_unhealthy,
    current_nonfinite,
    overcurrent,
    openloop_timeout,
    calibration_failed,
    timing_overrun,
};

inline const char *fault_reason_text(FaultReason reason)
{
    switch (reason) {
    case FaultReason::gate_disabled:
        return "gate disabled";
    case FaultReason::sensor_unhealthy:
        return "sensor unhealthy";
    case FaultReason::current_nonfinite:
        return "current nonfinite";
    case FaultReason::overcurrent:
        return "overcurrent";
    case FaultReason::openloop_timeout:
        return "open-loop timeout";
    case FaultReason::calibration_failed:
        return "calibration failed";
    case FaultReason::timing_overrun:
        return "timing overrun";
    default:
        return "none";
    }
}

} // namespace foc
