#include "foc_stm32.h"
#include "foc/engine.hpp"
#include "catalog.hpp"
#include <new>
namespace {
class Bridge final : public foc::Hardware {
public:
    explicit Bridge(foc_callbacks cb):cb(cb) {}
    bool initialize(foc::HardwareNeeds n) override {
        disable_gate(); bool ok=cb.initialize(cb.context,n.axes,n.encoder,n.current);disable_gate();return ok;
    }
    bool write_pwm(unsigned a,foc::Duty3 d) override { float v[]={d.a,d.b,d.c};return cb.pwm(cb.context,a,v); }
    bool read_encoder(unsigned a,float& v,bool m) override { return cb.encoder && cb.encoder(cb.context,a,&v,m); }
    bool read_current_volts(unsigned a,std::array<float,2>& v) override { return cb.current_volts && cb.current_volts(cb.context,a,v.data()); }
    uint64_t now_us() const override { return cb.time_us(cb.context); }
    void sleep_us(uint32_t t) override { cb.sleep_us(cb.context,t); }
    uint32_t stop_generation() const override { auto mask=enter();auto v=epoch;leave(mask);return v; }
    bool gate_enabled() const override { auto mask=enter();auto v=enabled;leave(mask);return v; }
    bool enable_gate(uint32_t e) override {
        auto mask=enter();bool ok=e==epoch;
        if(ok) { cb.gate_write(cb.context,1);enabled=true; } leave(mask);return ok;
    }
    void disable_gate() override { auto mask=enter();cb.gate_write(cb.context,0);enabled=false;leave(mask); }
    void emergency_stop() override { auto mask=enter();++epoch;cb.gate_write(cb.context,0);enabled=false;leave(mask); }
private:
    uint32_t enter() const { return cb.critical_enter(cb.context); }
    void leave(uint32_t m) const { cb.critical_exit(cb.context,m); }
    foc_callbacks cb; uint32_t epoch=0;bool enabled=false;
};
foc::Config convert(const foc_settings& s) {
    foc::Config c;
    c.bus_voltage=s.bus_voltage;c.voltage_limit=s.voltage_limit;c.alignment_voltage=s.alignment_voltage;
    c.current_limit=s.current_limit;c.velocity_limit=s.velocity_limit;c.shunt_ohms=s.shunt_ohms;c.amplifier_gain=s.amplifier_gain;
    c.current_p=s.current_p;c.current_i=s.current_i;c.velocity_p=s.velocity_p;c.velocity_i=s.velocity_i;c.position_p=s.position_p;
    c.pole_pairs={s.pole_pairs[0],s.pole_pairs[1]};c.openloop_timeout_ms=s.openloop_timeout_ms;c.max_step_gap_us=s.max_step_gap_us;
    return c;
}
bool occupied=false; // lifecycle belongs to one control context
}
struct foc_app {
    Bridge hardware; foc::Engine engine; foc::Session session; uint32_t epoch=0;
    foc_app(foc::Example e,foc::Config c,foc_callbacks cb):hardware(cb),engine(e,c,hardware),session(e,{c.velocity_limit,c.current_limit,1000},engine) {}
    void reconcile() { auto e=hardware.stop_generation();if(e!=epoch) { session.command({foc::CommandKind::stop});epoch=e; } }
};
extern "C" {
void foc_default_settings(foc_settings* s) {
    if(!s)return;
    foc::Config c;
    *s={c.bus_voltage,c.voltage_limit,c.alignment_voltage,c.current_limit,c.velocity_limit,c.shunt_ohms,c.amplifier_gain,
        c.current_p,c.current_i,c.velocity_p,c.velocity_i,c.position_p,{c.pole_pairs[0],c.pole_pairs[1]},c.openloop_timeout_ms,c.max_step_gap_us};
}
unsigned foc_example_count() { return foc::examples::catalog.size(); }
const char* foc_example_name(unsigned i) { return i<foc_example_count() ? foc::examples::catalog[i].name : nullptr; }
foc_app* foc_create(unsigned i,const foc_settings* s,const foc_callbacks* cb) {
    if(occupied || i>=foc_example_count() || !s || !cb || !cb->initialize || !cb->pwm || !cb->time_us || !cb->sleep_us || !cb->gate_write || !cb->critical_enter || !cb->critical_exit) return nullptr;
    const auto e=foc::examples::catalog[i];const auto c=convert(*s);
    if(!foc::valid_config(c,e.axes) || (foc::uses_sensor(e.mode)&&!cb->encoder) || (foc::uses_current(e.mode)&&!cb->current_volts)) return nullptr;
    auto* app=new(std::nothrow) foc_app(e,c,*cb);
    if(!app)return nullptr;
    if(!app->engine.init()) { delete app;return nullptr; }
    occupied=true;return app;
}
void foc_destroy(foc_app* a) { if(a) { delete a;occupied=false; } }
const char* foc_command(foc_app* a,const char* line) {
    if(!a)return "invalid app";
    const auto expected=a->hardware.stop_generation();
    a->reconcile();const auto c=foc::parse_command(line);
    if(c.kind==foc::CommandKind::stop) { a->hardware.emergency_stop();a->reconcile(); }
    a->engine.arm_epoch(expected);return a->session.command(c);
}
int foc_state(const foc_app* a) { if(!a || a->session.state()==foc::State::fault)return -1;return a->session.state()==foc::State::running ? 1 : 0; }
int foc_tick(foc_app* a) { if(!a)return -1;a->reconcile();if(foc_state(a)==1)a->session.step();else a->engine.sample_idle();return foc_state(a); }
void foc_emergency_stop(foc_app* a) { if(a)a->hardware.emergency_stop(); }
}
