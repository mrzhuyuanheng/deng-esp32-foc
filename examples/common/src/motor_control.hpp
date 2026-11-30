#pragma once

#include "session.hpp"
#include "as5600_sensor.hpp"
#include "current_sense_settings.hpp"
#include "fault_reason.hpp"
#include <cstdint>
#include <memory>

namespace foc::idf {

/// 在单个控制任务中组装并驱动最多两轴；BSP 使能必须先完成初始化。
/// 对象只在 init() 分配，稳定控制循环不创建驱动或传感器对象。
class MotorControl : public MotorPort
{
public:
    explicit MotorControl(const Example& example) : example_(example) {}

    bool init(); ///< 依次初始化 PWM、传感器、控制器和电流采样；保持输出关闭。

    /// 保存命令入队时的停止代数。start() 将其交给 BSP 原子比较后使能。
    void set_start_generation(uint32_t generation)
    {
        expected_generation_ = generation;
    }

    bool start() override; ///< 检查磁场、使能、等待电源，再按需执行阻塞对齐。
    void stop() override;  ///< 先关闭共享使能，再停止各轴。
    float initial_target(unsigned axis) const override;
    bool step(const float *targets) override;
    void sample_idle(); ///< 仅刷新传感器/相电流，不运行控制环；Iq/Id 可能保留旧值。

    /// axis 必须小于本示例 axes；返回内部快照的引用。
    const Sample& sample(unsigned axis) const
    {
        return axes_[axis].sample;
    }

    float phase_offset_volts(unsigned axis, CurrentPhase phase) const;

    FaultReason fault_reason() const
    {
        return fault_reason_;
    }

    void set_fault_reason(FaultReason reason)
    {
        fault_reason_ = reason;
    }

    float fault_ia() const { return fault_ia_; }
    float fault_ib() const { return fault_ib_; }

private:
    struct Axis
    {
        std::unique_ptr<BLDCDriver3PWM> driver;
        std::unique_ptr<CheckedAS5600> sensor;
        std::unique_ptr<InlineCurrentSense> current;
        std::unique_ptr<BLDCMotor> motor;
        Sample sample;
        bool aligned = false;
        unsigned overcurrent_samples = 0;
    };

    bool init_axis(unsigned axis,
                   const bsp_axis_config_t& pins,
                   const CurrentSenseSettings& current_settings);
    void configure_motor(BLDCMotor& motor);
    bool refresh_sample(unsigned axis);

    Example example_;
    Axis axes_[kMaxAxes];
    uint32_t expected_generation_ = 0;
    int64_t started_us_ = 0;
    FaultReason fault_reason_ = FaultReason::none;
    float fault_ia_ = 0;
    float fault_ib_ = 0;
};

} // namespace foc::idf
