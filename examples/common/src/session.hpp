#pragma once

#include "control_types.hpp"

namespace foc {

enum class CommandKind
{
    invalid,
    start,
    stop,
    target,
    status,
    help,
};

struct Command
{
    CommandKind kind = CommandKind::invalid;
    unsigned axis = 0; ///< 逻辑轴编号 0/1。
    float value = 0;   ///< 单位取决于模式：位置 rad、速度 rad/s、电流 A。
};

/// 纯文本解析：拒绝多余参数、非有限数值和非法轴编号；不访问任何外设。
Command parse_command(const char *line);

/// 检查模式对应的目标范围；诊断模式不接受目标。
bool target_valid(const Example& example, const Limits& limits, unsigned axis, float value);
const char *target_unit(Mode mode);

/// 状态机依赖的执行接口，便于脱离 SDK 测试。所有调用属于同一控制任务。
class MotorPort
{
public:
    virtual ~MotorPort() = default;
    virtual bool start() = 0; ///< 可能阻塞校准；false 会使 Session 锁存 fault。
    virtual void stop() = 0;
    virtual float initial_target(unsigned axis) const = 0;
    virtual bool step(const float *targets) = 0;
};

enum class State
{
    ready,
    running,
    fault,
};

/// 管理目标、启停和故障锁存，不持有驱动或任务资源。
/// fault 不能通过 stop/start 清除；修正硬件或参数后需重启应用。
class Session
{
public:
    Session(Example example, Limits limits, MotorPort& port);

    /// 执行已解析命令，返回静态回复字符串。start/step/stop 只在控制任务调用。
    const char *command(const Command& command);
    void step(); ///< 仅 running 时调用 MotorPort::step，失败则 trip。
    void trip(); ///< 关闭输出、清零目标并锁存故障。

    State state() const
    {
        return state_;
    }

    float target(unsigned axis) const
    {
        return axis < kMaxAxes ? targets_[axis] : 0;
    }

private:
    Example example_;
    Limits limits_;
    MotorPort& port_; ///< 借用；执行对象必须比 Session 活得更久。
    State state_ = State::ready;
    float targets_[kMaxAxes] = {};
};

} // namespace foc
