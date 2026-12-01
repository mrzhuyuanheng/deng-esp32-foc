#include <cassert>
#include <string>
#include <cstdio>
#include <functional>
#include <cmath>
#include "sdkconfig.h"
#include "bsp/esp-bsp.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/uart.h"
#include EXAMPLE_SOURCE

// 执行真实例程入口和公共流程，仅将外设/FOC/串口边界替换为主机替身。
// 不模拟实际 UART 字节解析、硬件时序或电机动力学。
// 在 delay hook 中观察每轮结果、注入下一轮命令；EndLoop 只用于结束测试循环。
struct EndLoop
{
};

[[maybe_unused]] static bool approximately_equal(float a, float b)
{
    return std::fabs(a - b) < 0.00001f;
}

int main(int argc, char **argv)
{
    const std::string scenario = argc > 1 ? argv[1] : "normal";
    const int failing_axis = TEST_AXES - 1;
    if (scenario == "driver-failure") {
        fake_driver_fail_axis = failing_axis;
    }
    if (scenario == "sensor-failure") {
        fake_sensor_fail_axis = failing_axis;
    }
    if (scenario == "calibration-failure") {
        fake_calibration_fail_axis = failing_axis;
    }
    if (scenario == "current-failure") {
        fake_current_fail_axis = failing_axis;
    }
    if (scenario == "console-failure") {
        fake_task_create_ok = false;
    }
    if (scenario == "control-failure") {
        fake_task_fail_name = "foc_control";
    }
    if (scenario == "rx-failure") {
        fake_task_fail_name = "console_rx";
    }
    if (scenario == "queue-failure") {
        fake_queue_create_ok = false;
    }
    int iterations = 0;
    // 校准阶段任一时刻只允许一轴 enabled。
    fake_calibration_hook = [] {
        assert(fake_gate);
        unsigned enabled = 0;
        for (auto *m : fake_motors) {
            if (m->enabled) {
                ++enabled;
            }
        }
        assert(enabled == 1); // dual motors must align sequentially
    };
    // 每次循环末检查副作用；数字期望值来自手算，避免测试复制生产算法。
    fake_delay_hook = [&](unsigned delay) {
        if (delay != 1) {
            return;
        }
        ++iterations;
#if TEST_MODE == 0
        assert(!fake_gate && fake_calibrations == 0 && fake_moved_targets.empty());
        if (iterations == 1) {
            fake_commands.push_back({'T', "1\n"});
            fake_commands.push_back({'U', "1\n"});
            fake_commands.push_back({'R', "\n"});
        }
        if (iterations == 3) {
            assert(command.callbacks.count('T') == 0 && command.callbacks.count('U') == 0);
            throw EndLoop{};
        }
#else
        assert(fake_gate && fake_motors.size() == TEST_AXES);
#if TEST_MODE != 0
        assert(fake_console_entry != nullptr);
        assert(fake_core == 1);
        for (const auto *task : fake_aux_tasks)
            assert(task->core == 0);
#endif
        assert(fake_sensor_ports.size() == (TEST_MODE == 1 ? 0 : TEST_AXES));
        assert(fake_current_axes.size() == (TEST_HAS_CURRENT ? TEST_AXES : 0));
        assert(fake_calibrations == (TEST_MODE == 1 ? 0 : TEST_AXES));
        auto& m = *fake_motors[0];
        const bool direct = TEST_MODE == 2 || TEST_MODE == 7;
        if (iterations == 1) {
            assert(m.enabled && m.linked_driver->group == 0);
            assert(m.phase_updates > 0); // arduino-foc 2.4 emits phase PWM only in loopFOC
            assert(m.controller == EXPECT_CONTROLLER && m.torque_controller == EXPECT_TORQUE);
            assert(m.foc_modulation == EXPECT_MODULATION);
#if TEST_HAS_CURRENT
            assert(m.linked_current);
#endif
            assert(approximately_equal(m.target, direct ? (TEST_MODE == 7 ? -0.3f : -1.0f) : 0.0f));
            fake_commands.push_back({'T', direct ? "0.505\n" : "0.005\n"});
#if TEST_AXES == 2
            assert(fake_motors[1]->linked_driver->group == 1);
            assert(static_cast<AS5600 *>(m.sensor)->axis == 0);
            assert(static_cast<AS5600 *>(fake_motors[1]->sensor)->axis == 1);
            fake_commands.push_back({'U', "-0.002\n"});
#endif
        }
        if (iterations == 3) {
#ifdef TEST_IMMEDIATE_TARGET
            assert(approximately_equal(m.target_at_foc, 0.005f));
#else
            assert(approximately_equal(m.target_at_foc,
                                       direct ? (TEST_MODE == 7 ? -0.3f : -1.0f) : 0));
#endif
        }
        if (iterations == 3) {
            assert(approximately_equal(m.target, direct ? 0.01f : 0.005f));
#if TEST_MODE != 0
#ifdef TEST_IMMEDIATE_TARGET
            assert(approximately_equal(fake_loop_setpoint, m.target));
#endif
#endif
            // 查询与诊断清零不得更改目标或从串口任务访问传感器。
            fake_commands.push_back({'R', "\n"});
            fake_commands.push_back({'D', "0\n"});
            fake_commands.push_back({'D', "\n"});
#if TEST_AXES == 2
            assert(approximately_equal(fake_motors[1]->target, -0.002f));
#endif
            fake_time_us += 2000000;
            fake_commands.push_back({'T', direct ? "0.501\n" : "0.001\n"});
        }
        if (iterations == 5) {
            assert(approximately_equal(m.target, direct ? 0.002f : 0.001f));
            fake_commands.push_back({'T', "nan\n"});
            fake_commands.push_back({'T', "1e9\n"});
            fake_commands.push_back({'T', "\n"});
        }
        if (iterations == 7) {
            assert(approximately_equal(m.target, direct ? 0.002f : 0.001f));
#if TEST_AXES == 2
            assert(approximately_equal(fake_motors[1]->target, -0.002f));
#endif
            if (direct)
                fake_commands.push_back({'T', "100\n"});
            else if (scenario == "timeout")
                fake_time_us += CONFIG_FOC_OPENLOOP_TIMEOUT_MS * 1000LL;
            else
                throw EndLoop{};
        }
        if (iterations == 9 && direct) {
            assert(approximately_equal(
                m.target, TEST_MODE == 7 ? 0.3f : 3.0f)); // explicit position output clamp
            throw EndLoop{};
        }
#endif
    };
    try {
        app_main();
    } catch (const EndLoop&) {
    }
    if (scenario == "normal") {
        assert(iterations > 0);
    } else {
        assert(!fake_gate);
        if (scenario == "timeout") {
            assert(iterations >= 7 && !fake_motors[0]->enabled);
            fake_uart_tx.clear();
            fake_commands.push_back({'T', "0.002\n"});
            fake_commands.push_back({'R', "\n"});
            fake_dispatch(0);
            assert(fake_uart_tx.find("control stopped; reset") != std::string::npos);
            assert(!fake_gate && !fake_motors[0]->enabled);
            const auto count = fake_motors.size();
            const auto ticks = iterations;
            app_main(); // startup-once guard must not reconstruct resources or re-enable
            assert(!fake_gate && fake_motors.size() == count && iterations == ticks);
        } else {
            assert(iterations == 0);
            if (scenario == "rx-failure") {
                for (const auto *task : fake_aux_tasks) {
                    assert(!task->alive);
                }
            }
            if (scenario == "calibration-failure" || scenario == "console-failure" ||
                scenario == "rx-failure" || scenario == "queue-failure") {
                assert(fake_calibrations == (TEST_MODE == 0 || TEST_MODE == 1 ? 0 : TEST_AXES));
                for (auto *m : fake_motors) {
                    assert(!m->enabled);
                }
            } else {
                assert(fake_calibrations == 0);
            }
        }
    }
    puts("PASS: native example startup, mode/target semantics, axes and failure cleanup");
}
