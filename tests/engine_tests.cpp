#include "foc/engine.hpp"
#include "catalog.hpp"
#include "common/base_classes/CurrentSense.h"
#include "BLDCMotor.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <cstring>
#include <new>
struct Fake : foc::Hardware {
    uint64_t time=1000000; uint32_t epoch=0; bool gate=false,encoder_ok=true,adc_ok=true,pwm_ok=true,magnet=true;
    unsigned reads=0,writes=0; bool stop_on_sleep=false;
    float angle=0.4f,va=1.65f,vb=1.65f; foc::Duty3 duty[2]{};
    bool initialize(foc::HardwareNeeds) override { gate=false;return true; }
    bool write_pwm(unsigned a,foc::Duty3 d) override {
        for(float v:{d.a,d.b,d.c}) assert(std::isfinite(v)&&v>=0&&v<=1);
        duty[a]=d;++writes;return pwm_ok;
    }
    bool read_encoder(unsigned,float& v,bool m) override { v=angle;return encoder_ok&&(!m||magnet); }
    bool read_current_volts(unsigned,std::array<float,2>& v) override { ++reads;v={va,vb};return adc_ok; }
    uint64_t now_us() const override { return time; }
    void sleep_us(uint32_t us) override { time+=us;if(stop_on_sleep&&gate)emergency_stop(); }
    uint32_t stop_generation() const override { return epoch; }
    bool enable_gate(uint32_t e) override { if(e!=epoch)return false;gate=true;return true; }
    void disable_gate() override { gate=false; }
    bool gate_enabled() const override { return gate; }
    void emergency_stop() override { ++epoch;gate=false; }
};
foc::Config config() {
    foc::Config c;
    for(auto& k:c.calibration) { k.sensor_known=true;k.current_alignment_known=true; }
    return c;
}
struct Transform : CurrentSense {
    Transform() { pinA=0;pinB=1;pinC=_NC; }
    int init() override { return 1; }
    PhaseCurrent_s getPhaseCurrents() override { return {1,-0.5f,0}; }
};
int main() {
    using namespace foc;
    // Heap construction must not rely on the zero-filled storage of Arduino global objects.
    alignas(BLDCMotor) unsigned char storage[sizeof(BLDCMotor)];
    std::memset(storage,0xAB,sizeof(storage));auto* motor=new(storage) BLDCMotor(7);
    assert(motor->shaft_angle==0 && motor->shaft_velocity==0 && motor->electrical_angle==0);
    assert(motor->feed_forward_current.d==0 && motor->feed_forward_current.q==0);
    assert(motor->feed_forward_voltage.d==0 && motor->feed_forward_voltage.q==0);
    motor->~BLDCMotor();
    Transform t;
    auto dq=t.getFOCCurrents(0);assert(std::fabs(dq.d-1)<1e-5f && std::fabs(dq.q)<1e-5f);
    dq=t.getFOCCurrents(_PI_2);assert(std::fabs(dq.d)<1e-5f && std::fabs(dq.q+1)<1e-5f);
    for(auto e:examples::catalog) {
        Fake h;Engine engine(e,config(),h);assert(engine.init());assert(!h.gate);
        if(e.mode==Mode::diagnostics) { assert(!engine.start());engine.sample_idle();continue; }
        assert(engine.start());assert(h.gate);
        if(position_mode(e.mode)) assert(std::fabs(engine.initial_target(0)-h.angle)<1e-4f);
        float targets[2]={0.1f,0.2f};
        auto n=h.reads;h.time+=1000;assert(engine.step(targets));
        if(uses_current(e.mode)) assert(h.reads-n==e.axes);
        if(!(h.duty[0].a>0 && h.duty[0].a<1)) std::fprintf(stderr,"mode=%s duty=%f,%f,%f\n",e.name,h.duty[0].a,h.duty[0].b,h.duty[0].c);
        assert(h.duty[0].a>0 && h.duty[0].a<1);
        { Engine duplicate(e,config(),h);assert(!duplicate.init()); } assert(h.gate);
        h.emergency_stop();assert(!engine.step(targets));assert(!h.gate);
        engine.arm_epoch(0);assert(!engine.start());
    }
    for(int fault=0;fault<6;++fault) {
        Fake h;Engine e(examples::catalog[4],config(),h);assert(e.init());assert(e.start());
        float targets[2]={0.1f,0};h.time+=1000;
        if(fault==0)h.encoder_ok=false;
        if(fault==1)h.adc_ok=false;
        if(fault==2)h.pwm_ok=false;
        if(fault==3)h.time+=6000;
        if(fault==4)h.va=3.0f;
        if(fault==5)targets[0]=std::numeric_limits<float>::quiet_NaN();
        assert(!e.step(targets));assert(!h.gate);
    }
    { Fake h;Engine e(examples::catalog[4],config(),h);assert(e.init());h.magnet=false;assert(!e.start());assert(!h.gate); }
    { Fake h;auto c=config();c.calibration[0].sensor_known=false;
      Engine e(examples::catalog[3],c,h);assert(e.init());assert(!e.start());assert(!h.gate); } // stationary encoder cannot align
    { Fake h;Engine e(examples::catalog[4],config(),h);assert(e.init());h.stop_on_sleep=true;
      assert(!e.start());assert(!h.gate); } // stop while start is waiting for gate supply
    { Fake h;Engine e(examples::catalog[3],config(),h);assert(e.init());assert(e.start());
      float targets[2]={5,0};h.time+=1000;assert(e.step(targets));h.time+=1000;assert(e.step(targets));
      e.stop();assert(e.start());targets[0]=0;h.time+=1000;assert(e.step(targets));
      assert(std::fabs(h.duty[0].a-0.5f)<1e-5f&&std::fabs(h.duty[0].b-0.5f)<1e-5f&&std::fabs(h.duty[0].c-0.5f)<1e-5f); }
    { Fake h;auto c=config();c.openloop_timeout_ms=1000;Engine e(examples::catalog[1],c,h);assert(e.init());assert(e.start());
      float targets[2]={1,0};for(int i=0;i<1000;++i){h.time+=1000;assert(e.step(targets));}
      h.time+=1000;assert(!e.step(targets));assert(!h.gate); }
    { Fake h;Engine e(examples::catalog[4],config(),h);assert(e.init());assert(e.start());
      h.va+=0.1f;h.vb-=0.05f;h.time+=1000;float targets[2]={0,0};assert(e.step(targets));
      assert(std::fabs(e.sample(0).ia-0.2f)<1e-3f);assert(std::fabs(e.sample(0).ib+0.1f)<1e-3f); }
    puts("PASS: real FOC transforms, 11 modes/configurations, calibration bypass, duty limits, current conversion, timing and I/O faults, emergency epoch");
}
