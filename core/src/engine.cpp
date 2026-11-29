#include "foc/engine.hpp"
#include "runtime.hpp"
#include "BLDCMotor.h"
#include <algorithm>
#include <cmath>

namespace foc {
bool valid_config(const Config& c, unsigned axes) {
    if (axes < 1 || axes > 2) return false;
    for (float v : {c.bus_voltage,c.voltage_limit,c.alignment_voltage,c.current_limit,c.velocity_limit,
                    c.shunt_ohms,c.amplifier_gain}) if (!std::isfinite(v) || v <= 0) return false;
    for (float v : {c.current_p,c.current_i,c.velocity_p,c.velocity_i,c.position_p})
        if (!std::isfinite(v) || v < 0) return false;
    if (c.voltage_limit > c.bus_voltage/2 || c.alignment_voltage > c.voltage_limit ||
        c.openloop_timeout_ms < 1000 || c.openloop_timeout_ms > 30000 || c.max_step_gap_us < 1000) return false;
    for (unsigned i=0;i<axes;++i) {
        const auto& k=c.calibration[i];
        if(c.pole_pairs[i]<1 || c.pole_pairs[i]>100) return false;
        if(k.sensor_known && ((k.direction != 1 && k.direction != -1) || !std::isfinite(k.electrical_zero))) return false;
    }
    return true;
}
namespace {
class Driver final : public BLDCDriver {
public:
    Driver(Hardware& h,unsigned i,float supply) : io(h),axis(i) {
        voltage_power_supply=supply; voltage_limit=supply; pwm_frequency=0;
        dc_a=dc_b=dc_c=0;
    }
    int init() override { initialized=true; disable(); return healthy; }
    void enable() override { setPwm(0,0,0); }
    void disable() override { setPwm(0,0,0); }
    void setPhaseState(PhaseState a,PhaseState b,PhaseState c) override {
        // Sine/SVPWM need PHASE_ON only. Other modulation needs a richer hardware interface.
        if(a!=PHASE_ON || b!=PHASE_ON || c!=PHASE_ON) { healthy=false; io.disable_gate(); }
    }
    void setPwm(float a,float b,float c) override {
        if(!std::isfinite(a)||!std::isfinite(b)||!std::isfinite(c)) { healthy=false; io.disable_gate(); }
        if(!healthy || !io.gate_enabled()) a=b=c=0;
        dc_a=std::clamp(a/voltage_power_supply,0.0f,1.0f);
        dc_b=std::clamp(b/voltage_power_supply,0.0f,1.0f);
        dc_c=std::clamp(c/voltage_power_supply,0.0f,1.0f);
        if(!io.write_pwm(axis,{dc_a,dc_b,dc_c})) { healthy=false; io.disable_gate(); }
    }
    Hardware& io; unsigned axis; bool healthy=true;
};
class Encoder final : public Sensor {
public:
    Encoder(Hardware& h,unsigned i) : io(h),axis(i) {}
    bool verify() {
        float angle=0;
        if(!healthy || !io.read_encoder(axis,angle,true) || !valid(angle)) fail();
        return healthy;
    }
    bool begin() { if(!verify()) return false; Sensor::init(); return healthy; }
    float getSensorAngle() override {
        float angle=last;
        if(!healthy || !io.read_encoder(axis,angle,(++reads%100)==0) || !valid(angle)) fail();
        else last=angle;
        return last;
    }
    bool healthy=true;
private:
    bool valid(float a) { return std::isfinite(a) && a>=0 && a<_2PI; }
    void fail() { healthy=false; io.disable_gate(); }
    Hardware& io; unsigned axis,reads=0; float last=0;
};
class Currents final : public CurrentSense {
public:
    Currents(Hardware& h,unsigned i,const Config& cfg) : io(h),axis(i),trip(std::max(1.0f,2*cfg.current_limit)) {
        pinA=0; pinB=1; pinC=_NC;
        gain_a=gain_b=gain_c=1/(cfg.shunt_ohms*cfg.amplifier_gain);
        offset_ia=offset_ib=offset_ic=0;
        skip_align=cfg.calibration[i].current_alignment_known;
    }
    int init() override {
        std::array<float,2> sum{};
        for(unsigned n=0;n<512;++n) {
            std::array<float,2> v{};
            if(!io.read_current_volts(axis,v) || !std::isfinite(v[0]) || !std::isfinite(v[1])) { fail(); return 0; }
            sum[0]+=v[0]; sum[1]+=v[1]; io.sleep_us(1000);
        }
        offset_ia=sum[0]/512; offset_ib=sum[1]/512;
        if(offset_ia<0.3f || offset_ia>3.0f || offset_ib<0.3f || offset_ib>3.0f) { fail(); return 0; }
        initialized=true; return 1;
    }
    PhaseCurrent_s getPhaseCurrents() override {
        std::array<float,2> v{};
        if(!healthy || !io.read_current_volts(axis,v) || !std::isfinite(v[0]) || !std::isfinite(v[1])) { fail(); return {}; }
        auto phase=[&](int pin,float offset,float gain) { return pin==_NC ? 0.0f : (v[static_cast<unsigned>(pin)]-offset)*gain; };
        last={phase(pinA,offset_ia,gain_a),phase(pinB,offset_ib,gain_b),phase(pinC,offset_ic,gain_c)};
        // Two measured phases: the unmeasured phase is minus their sum.
        if(!std::isfinite(last.a)||!std::isfinite(last.b)||!std::isfinite(last.c) ||
           std::max({std::fabs(last.a),std::fabs(last.b),std::fabs(last.c),std::fabs(last.a+last.b+last.c)})>trip) fail();
        return last;
    }
    PhaseCurrent_s last{}; bool healthy=true;
private:
    void fail() { healthy=false; io.disable_gate(); }
    Hardware& io; unsigned axis; float trip;
};
}
struct Engine::Impl {
    struct Axis {
        std::unique_ptr<Driver> driver;
        std::unique_ptr<Encoder> sensor;
        std::unique_ptr<Currents> current;
        std::unique_ptr<BLDCMotor> motor;
        Sample sample; bool aligned=false;
    };
    Example example; Config config; Hardware& io; Axis axes[2];
    uint32_t expected_epoch=0;
    uint64_t started_us=0,last_us=0;
    bool initialized=false,clock_bound=false,attempted=false;
    Impl(Example e,Config c,Hardware& h) : example(e),config(c),io(h) {}
    bool healthy(unsigned i) const {
        const auto& a=axes[i];
        return a.driver->healthy && (!a.sensor||a.sensor->healthy) && (!a.current||a.current->healthy);
    }
    void refresh(unsigned i) {
        auto& a=axes[i]; auto& s=a.sample;
        if(a.sensor) { s.sensor_ok=a.sensor->healthy; s.angle=a.motor->shaft_angle; s.velocity=a.motor->shaft_velocity; }
        if(a.current) {
            s.ia=a.current->last.a; s.ib=a.current->last.b;
            s.iq=a.motor->current.q; s.id=a.motor->current.d;
        }
    }
};
Engine::Engine(Example e,Config c,Hardware& h) : p_(std::make_unique<Impl>(e,c,h)) {}
Engine::~Engine() { if(p_->clock_bound) { stop(); detail::release_clock(&p_->io); } }
bool Engine::init() {
    auto& p=*p_; const auto& c=p.config;
    if(p.attempted || !valid_config(c,p.example.axes)) return false;
    p.attempted=true;
    if(!detail::bind_clock(&p.io)) return false;
    p.clock_bound=true;
    if(!p.io.initialize({p.example.axes,uses_sensor(p.example.mode),uses_current(p.example.mode)})) { p.io.disable_gate(); return false; }
    p.io.disable_gate();
    for(unsigned i=0;i<p.example.axes;++i) {
        auto& a=p.axes[i];
        a.driver=std::make_unique<Driver>(p.io,i,c.bus_voltage);
        if(!a.driver->init()) return false;
        if(uses_sensor(p.example.mode)) {
            a.sensor=std::make_unique<Encoder>(p.io,i);
            if(!a.sensor->begin()) return false;
        }
        a.motor=std::make_unique<BLDCMotor>(c.pole_pairs[i]); auto& m=*a.motor;
        m.linkDriver(a.driver.get()); if(a.sensor) m.linkSensor(a.sensor.get());
        m.voltage_limit=c.voltage_limit; m.voltage_sensor_align=c.alignment_voltage;
        m.current_limit=c.current_limit; m.velocity_limit=c.velocity_limit;
        m.foc_modulation=p.example.modulation==Modulation::space_vector ? FOCModulationType::SpaceVectorPWM : FOCModulationType::SinePWM;
        m.torque_controller=uses_current(p.example.mode) ? TorqueControlType::foc_current : TorqueControlType::voltage;
        switch(p.example.mode) {
        case Mode::open_velocity:m.controller=MotionControlType::velocity_openloop;break;
        case Mode::velocity_voltage:case Mode::velocity_current:m.controller=MotionControlType::velocity;break;
        case Mode::position_current:m.controller=MotionControlType::angle;break;
        default:m.controller=MotionControlType::torque;break;
        }
        m.PID_velocity.P=c.velocity_p; m.PID_velocity.I=c.velocity_i; m.PID_velocity.D=0; m.LPF_velocity.Tf=0.01f;
        m.P_angle.P=c.position_p;
        m.PID_current_q.P=m.PID_current_d.P=c.current_p;
        m.PID_current_q.I=m.PID_current_d.I=c.current_i;
        m.PID_current_q.D=m.PID_current_d.D=0;
        m.LPF_current_q.Tf=m.LPF_current_d.Tf=0.002f;
        if(c.calibration[i].sensor_known) {
            m.sensor_direction=c.calibration[i].direction==1 ? Direction::CW : Direction::CCW;
            m.zero_electric_angle=c.calibration[i].electrical_zero;
        }
        if(uses_current(p.example.mode)) {
            a.current=std::make_unique<Currents>(p.io,i,c);
            a.current->linkDriver(a.driver.get());
            if(!a.current->init()) return false;
            m.linkCurrentSense(a.current.get());
        }
        if(!m.init()) return false;
        m.disable();
    }
    p.initialized=true; sample_idle(); return true;
}
void Engine::arm_epoch(uint32_t e) { p_->expected_epoch=e; }
bool Engine::start() {
    auto& p=*p_;
    if(!p.initialized || p.example.mode==Mode::diagnostics) return false;
    for(unsigned i=0;i<p.example.axes;++i) {
        auto& a=p.axes[i];
        if(a.sensor && !a.sensor->verify()) return false;
        if(!p.healthy(i)) return false;
    }
    if(!p.io.enable_gate(p.expected_epoch)) return false;
    p.io.sleep_us(20000);
    if(!p.io.gate_enabled()) return false;
    for(unsigned i=0;i<p.example.axes;++i) {
        auto& a=p.axes[i]; a.motor->enable();
        if(!a.aligned && a.sensor) {
            if(!a.motor->initFOC() || !p.healthy(i) || !p.io.gate_enabled()) { stop(); return false; }
            a.aligned=true;
        }
        a.motor->disable();
    }
    if(!p.io.gate_enabled()) return false;
    for(unsigned i=0;i<p.example.axes;++i) {
        auto& a=p.axes[i]; a.motor->enable();
        // Calibration or a previous run must not leave a torque demand for the first loopFOC.
        a.motor->current_sp=0; a.motor->voltage={0,0}; a.motor->target=0;
        if(a.sensor) { a.sensor->update(); a.motor->shaft_angle=a.motor->shaftAngle(); }
        if(!p.healthy(i)) { stop(); return false; }
    }
    p.started_us=p.last_us=p.io.now_us(); return true;
}
void Engine::stop() {
    p_->io.disable_gate();
    for(auto& a:p_->axes) if(a.motor) a.motor->disable();
}
float Engine::initial_target(unsigned i) const { return i<p_->example.axes && p_->axes[i].motor && position_mode(p_->example.mode) ? p_->axes[i].motor->shaft_angle : 0; }
bool Engine::step(const float* targets) {
    auto& p=*p_; auto now=p.io.now_us();
    auto fail=[&]() { stop(); return false; };
    if(!p.initialized || !targets || !p.io.gate_enabled() || now<p.last_us || now-p.last_us>p.config.max_step_gap_us) return fail();
    if(p.example.mode==Mode::open_velocity && now-p.started_us>p.config.openloop_timeout_ms*1000ULL) return fail();
    p.last_us=now;
    for(unsigned i=0;i<p.example.axes;++i) {
        auto& a=p.axes[i]; auto& m=*a.motor;
        if(!target_valid(p.example,{p.config.velocity_limit,p.config.current_limit,1000},i,targets[i])) return fail();
        m.loopFOC();
        if(!p.healthy(i) || !p.io.gate_enabled()) return fail();
        if(a.sensor) m.shaft_angle=m.shaftAngle();
        float target=targets[i];
        if(p.example.mode==Mode::position_voltage || p.example.mode==Mode::position_torque) {
            float bound=p.example.mode==Mode::position_voltage ? m.voltage_limit : m.current_limit;
            target=std::clamp((target-m.shaft_angle)*p.config.position_p,-bound,bound);
        }
        m.move(target); p.refresh(i);
        if(!p.healthy(i)) return fail();
    }
    return true;
}
void Engine::sample_idle() {
    if(!p_->initialized) return;
    for(unsigned i=0;i<p_->example.axes;++i) {
        auto& a=p_->axes[i];
        if(a.sensor) { a.sensor->update(); a.motor->shaft_angle=a.sensor->getAngle(); a.motor->shaft_velocity=a.sensor->getVelocity(); }
        if(a.current) a.current->getPhaseCurrents();
        p_->refresh(i);
    }
}
const Sample& Engine::sample(unsigned i) const { static const Sample empty{}; return i<2 ? p_->axes[i].sample : empty; }
float Engine::offset(unsigned i,bool b) const {
    auto* c=i<2 ? p_->axes[i].current.get() : nullptr;
    return c ? (b ? c->offset_ib : c->offset_ia) : 0;
}
}
