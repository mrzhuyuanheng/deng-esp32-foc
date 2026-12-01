#pragma once
#include "runtime_diagnostics.hpp"
#include "bsp/config.h"
#include "freertos/FreeRTOS.h"

namespace foc::detail {
// 跨任务接口只含数值，不暴露电机/传感器/UART句柄。
struct AxisStatus
{
    float target = 0, applied = 0, angle = 0, speed = 0;
    float iq_set = 0, iq = 0, id = 0, uq = 0;
    bool has_current = false;
};

struct Snapshot
{
    AxisStatus axes[BSP_MOTOR_AXIS_COUNT];
    DurationStats periods, steps, reads[BSP_MOTOR_AXIS_COUNT];
    uint64_t failures[BSP_MOTOR_AXIS_COUNT] = {};
    DurationStats apply_latency;
    uint64_t missed_periods = 0;
    uint32_t applied_sequence = 0;
    bool gate = false;
};

struct TargetRequest
{
    float values[BSP_MOTOR_AXIS_COUNT] = {};
    uint32_t sequence = 0;
    int64_t received_us = 0;
    bool reset_diagnostics = false;
};

struct ConsoleDiagnostics
{
    Snapshot snapshot;
    DurationStats commands;
    uint32_t accepted = 0;
};

// 所有锁操作限制在此类内部；临界区仅复制数据，不访问外设或格式化。
class RuntimeExchange
{
public:
    float target(unsigned axis)
    {
        portENTER_CRITICAL(&lock_);
        const float value = axis < BSP_MOTOR_AXIS_COUNT ? request_.values[axis] : 0;
        portEXIT_CRITICAL(&lock_);
        return value;
    }

    bool submit_target(unsigned axis, float value, int64_t received_us)
    {
        portENTER_CRITICAL(&lock_);
        if (!accepting_ || axis >= BSP_MOTOR_AXIS_COUNT) {
            portEXIT_CRITICAL(&lock_);
            return false;
        }
        request_.values[axis] = value;
        ++request_.sequence;
        request_.received_us = received_us;
        portEXIT_CRITICAL(&lock_);
        return true;
    }

    TargetRequest consume_targets()
    {
        portENTER_CRITICAL(&lock_);
        const auto request = request_;
        request_.reset_diagnostics = false;
        portEXIT_CRITICAL(&lock_);
        return request;
    }

    void stop_accepting()
    {
        portENTER_CRITICAL(&lock_);
        accepting_ = false;
        portEXIT_CRITICAL(&lock_);
    }

    void request_reset(bool immediate_snapshot = false)
    {
        portENTER_CRITICAL(&lock_);
        request_.reset_diagnostics = true;
        commands_ = {};
        // 旧同步模式允许同一批D0/D立即看到清零；实际控制统计仍由控制任务重置。
        if (immediate_snapshot) {
            snapshot_.periods = {};
            snapshot_.steps = {};
            snapshot_.apply_latency = {};
            snapshot_.missed_periods = 0;
            for (unsigned i = 0; i < BSP_MOTOR_AXIS_COUNT; ++i) {
                snapshot_.reads[i] = {};
                snapshot_.failures[i] = 0;
            }
        }
        portEXIT_CRITICAL(&lock_);
    }

    void record_command(int64_t elapsed_us)
    {
        portENTER_CRITICAL(&lock_);
        commands_.record(elapsed_us);
        portEXIT_CRITICAL(&lock_);
    }

    void publish(const Snapshot& snapshot)
    {
        portENTER_CRITICAL(&lock_);
        snapshot_ = snapshot;
        portEXIT_CRITICAL(&lock_);
    }

    Snapshot snapshot()
    {
        portENTER_CRITICAL(&lock_);
        const auto snapshot = snapshot_;
        portEXIT_CRITICAL(&lock_);
        return snapshot;
    }

    ConsoleDiagnostics diagnostics()
    {
        portENTER_CRITICAL(&lock_);
        const ConsoleDiagnostics result{snapshot_, commands_, request_.sequence};
        portEXIT_CRITICAL(&lock_);
        return result;
    }

private:
    portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
    TargetRequest request_;
    Snapshot snapshot_;
    DurationStats commands_;
    bool accepting_ = true;
};
} // namespace foc::detail
