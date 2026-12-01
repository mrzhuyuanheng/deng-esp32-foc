#include <cassert>
#include <string>
#include <cstdio>
#include <functional>
#include <cmath>
#include EXAMPLE_SOURCE
// Native main.cpp + callback wiring, with peripheral/FOC boundaries replaced.
// Not a UART parser, hardware timing or motor-dynamics simulation.
struct EndLoop {};
[[maybe_unused]] static bool close(float a,float b) {return std::fabs(a-b)<0.00001f;}
int main(int argc,char** argv) {
    const std::string scenario=argc>1?argv[1]:"normal";
    const int failing_axis=TEST_AXES-1;
    if(scenario=="driver-failure") fake_driver_fail_axis=failing_axis;
    if(scenario=="sensor-failure") fake_sensor_fail_axis=failing_axis;
    if(scenario=="calibration-failure") fake_calibration_fail_axis=failing_axis;
    if(scenario=="current-failure") fake_current_fail_axis=failing_axis;
    int iterations=0;
    fake_calibration_hook=[] {
        assert(fake_gate);
        unsigned enabled=0;
        for(auto* m:fake_motors) if(m->enabled) ++enabled;
        assert(enabled==1); // dual motors must align sequentially
    };
    fake_delay_hook=[&](unsigned delay) {
        if(delay!=1) return;
        ++iterations;
#if TEST_MODE == 0
        assert(!fake_gate && fake_calibrations==0 && fake_moved_targets.empty());
        if(iterations==1) {fake_commands.push_back({'T',"1\n"});fake_commands.push_back({'U',"1\n"});}
        if(iterations==3) {assert(command.callbacks.count('T')==0 && command.callbacks.count('U')==0);throw EndLoop{};}
#else
        assert(fake_gate && fake_motors.size()==TEST_AXES);
        assert(fake_calibrations==(TEST_MODE==1?0:TEST_AXES));
        auto& m=*fake_motors[0];
        const bool direct=TEST_MODE==2 || TEST_MODE==7;
        if(iterations==1) {
            assert(m.enabled && m.linked_driver->group==0);
            assert(m.phase_updates>0); // arduino-foc 2.4 emits phase PWM only in loopFOC
            assert(m.controller==EXPECT_CONTROLLER && m.torque_controller==EXPECT_TORQUE);
            assert(m.foc_modulation==EXPECT_MODULATION);
#if TEST_HAS_CURRENT
            assert(m.linked_current);
#endif
            assert(close(m.target,direct ? (TEST_MODE==7?-0.3f:-1.0f) : 0.0f));
            fake_commands.push_back({'T',direct ? "0.505\n" : "0.005\n"});
#if TEST_AXES == 2
            assert(fake_motors[1]->linked_driver->group==1);
            assert(static_cast<AS5600*>(m.sensor)->axis==0);
            assert(static_cast<AS5600*>(fake_motors[1]->sensor)->axis==1);
            fake_commands.push_back({'U',"-0.002\n"});
#endif
        }
        if(iterations==3) {
            assert(close(m.target,direct?0.01f:0.005f));
#if TEST_AXES == 2
            assert(close(fake_motors[1]->target,-0.002f));
#endif
            fake_time_us+=2000000;
            fake_commands.push_back({'T',direct ? "0.501\n" : "0.001\n"});
        }
        if(iterations==5) {
            assert(close(m.target,direct?0.002f:0.001f));
            fake_commands.push_back({'T',"nan\n"});fake_commands.push_back({'T',"1e9\n"});
            fake_commands.push_back({'T',"\n"});
        }
        if(iterations==7) {
            assert(close(m.target,direct?0.002f:0.001f));
#if TEST_AXES == 2
            assert(close(fake_motors[1]->target,-0.002f));
#endif
            if(direct) fake_commands.push_back({'T',"100\n"});
            else if(scenario=="timeout") fake_time_us+=CONFIG_FOC_OPENLOOP_TIMEOUT_MS*1000LL;
            else throw EndLoop{};
        }
        if(iterations==9 && direct) {
            assert(close(m.target,TEST_MODE==7?0.3f:3.0f)); // explicit position output clamp
            throw EndLoop{};
        }
#endif
    };
    try { app_main(); } catch(const EndLoop&) {}
    if(scenario=="normal") assert(iterations>0);
    else {
        assert(!fake_gate);
        if(scenario=="timeout") assert(iterations>=7 && !fake_motors[0]->enabled);
        else {
            assert(iterations==0);
            if(scenario=="calibration-failure") {
                assert(fake_calibrations==TEST_AXES);
                for(auto* m:fake_motors) assert(!m->enabled);
            } else assert(fake_calibrations==0);
        }
    }
    puts("PASS: native example startup, mode/target semantics, axes and failure cleanup");
}
