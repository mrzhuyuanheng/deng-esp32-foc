#include "sdkconfig.h"
#include "esp_simplefoc.h"
#include "bsp/esp-bsp.h"

#include "driver/uart_vfs.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cmath>
#include <cstdio>

// Follow Espressif's foc_velocity_control: native objects and one control loop.
BLDCMotor motor(CONFIG_FOC_POLE_PAIRS_M0);
BLDCDriver3PWM driver(BSP_M0_PWM_A, BSP_M0_PWM_B, BSP_M0_PWM_C);
float target_value = 0.0f;
Commander command(Serial, '\n', true);

void on_target(char *args)
{
    const float previous = target_value;
    command.scalar(&target_value, args);
    if (!std::isfinite(target_value) || std::fabs(target_value) > CONFIG_FOC_SPEED_LIMIT) {
        target_value = previous;
        std::puts("target rejected: nonfinite or outside configured limit");
    }
}

void on_status(char *)
{
    std::printf("target=%.6f rad/s applied=%.6f speed=%.6f rad/s gate=%d\n",
                static_cast<double>(target_value),
                static_cast<double>(motor.target),
                static_cast<double>(motor.shaft_velocity),
                bsp_motor_gate_is_enabled());
}

extern "C" void app_main(void)
{
    static_assert(CONFIG_FREERTOS_HZ == 1000, "Set FreeRTOS tick rate to 1000 Hz");
    if (bsp_motor_gate_init() != ESP_OK) {
        return;
    }
    Serial.begin(115200);
    uart_vfs_dev_use_driver(0);
    command.decimal_places = 6;
    std::puts("05_openloop_velocity: automatic open-loop startup; target initially zero");
    if (CONFIG_FOC_OUTPUT_MV > CONFIG_FOC_BUS_MV / 2 ||
        CONFIG_FOC_ALIGN_MV > CONFIG_FOC_OUTPUT_MV) {
        std::puts("invalid bus/output/alignment voltage configuration");
        return;
    }

    driver.voltage_power_supply = CONFIG_FOC_BUS_MV / 1000.0f;
    driver.voltage_limit = driver.voltage_power_supply;
    if (!driver.init(0)) {
        std::puts("PWM initialization failed");
        return;
    }
    driver.disable();
    motor.linkDriver(&driver);
    motor.controller = MotionControlType::velocity_openloop;
    motor.torque_controller = TorqueControlType::voltage;
    motor.foc_modulation = FOCModulationType::SinePWM;
    motor.voltage_limit = CONFIG_FOC_OUTPUT_MV / 1000.0f;
    motor.voltage_sensor_align = CONFIG_FOC_ALIGN_MV / 1000.0f;
    motor.current_limit = CONFIG_FOC_CURRENT_MA / 1000.0f;
    motor.velocity_limit = CONFIG_FOC_SPEED_LIMIT;

    if (!motor.init()) {
        std::puts("motor initialization failed");
        return;
    }

    // DengFOC V4 has one shared gate-driver supply enable, not per-axis enables.
    if (bsp_motor_gate_enable(bsp_motor_gate_generation()) != ESP_OK) {
        bsp_motor_gate_disable();
        motor.disable();
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(20));
    command.add('T', on_target, "M0 target (rad/s)");
    command.add('R', on_status, "target and measurements");
    std::puts("ready: T<value> | T (query) | R | ?; echo enabled; use LF endings");
    const int64_t started_us = esp_timer_get_time();
    while (true) {
        if (esp_timer_get_time() - started_us > CONFIG_FOC_OPENLOOP_TIMEOUT_MS * 1000LL) {
            bsp_motor_gate_disable();
            motor.disable();
            std::puts("open-loop time limit reached; reset to run again");
            return;
        }
        // arduino-foc 2.4 writes phase PWM in loopFOC, including open-loop modes.
        motor.loopFOC();
        motor.move(target_value);
        command.run();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
