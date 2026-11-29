#pragma once
#include "foc/types.hpp"
#include "foc/config.hpp"
#include "foc/hal.hpp"
#include <memory>
namespace foc {
// All control modes, alignment, current conversion and limits live here, shared by every platform.
// One Engine per application, up to two axes. No heap allocation in step().
class Engine final : public MotorPort {
public:
    Engine(Example, Config, Hardware&);
    ~Engine() override;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    bool init();
    void arm_epoch(uint32_t);
    bool start() override;
    void stop() override;
    float initial_target(unsigned) const override;
    bool step(const float*) override;
    void sample_idle();
    const Sample& sample(unsigned) const;
    float offset(unsigned axis, bool phase_b) const;
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
}
