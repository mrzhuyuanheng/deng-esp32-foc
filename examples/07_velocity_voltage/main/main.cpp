#include "sdkconfig.h"
#include "esp_simplefoc.h"
#include "bsp/esp-bsp.h"

#include "driver/uart_vfs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cmath>
#include <cstdio>

// Follow Espressif's foc_velocity_control: native objects and one control loop.
BLDCMotor motor(CONFIG_FOC_POLE_PAIRS_M0);
BLDCDriver3PWM driver(BSP_M0_PWM_A, BSP_M0_PWM_B, BSP_M0_PWM_C);
AS5600 sensor(static_cast<i2c_port_t>(BSP_M0_I2C_PORT),
              static_cast<gpio_num_t>(BSP_M0_I2C_SCL),
              static_cast<gpio_num_t>(BSP_M0_I2C_SDA));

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
    std::puts("07_velocity_voltage: automatic startup calibration; rotor may move");
    if (CONFIG_FOC_OUTPUT_MV > CONFIG_FOC_BUS_MV / 2 ||
        CONFIG_FOC_ALIGN_MV > CONFIG_FOC_OUTPUT_MV) {
        std::puts("invalid bus/output/alignment voltage configuration");
        return;
    }

    sensor.init(); // upstream AS5600 owns I2C; do not also call bsp_i2c_init()
    const float angle = sensor.getSensorAngle();
    if (!std::isfinite(angle) || angle < 0) {
        std::puts("AS5600 read failed; check wiring and reset");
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
    motor.linkSensor(&sensor);
    motor.controller = MotionControlType::velocity;
    motor.torque_controller = TorqueControlType::voltage;
    motor.foc_modulation = FOCModulationType::SinePWM;
    motor.voltage_limit = CONFIG_FOC_OUTPUT_MV / 1000.0f;
    motor.voltage_sensor_align = CONFIG_FOC_ALIGN_MV / 1000.0f;
    motor.current_limit = CONFIG_FOC_CURRENT_MA / 1000.0f;
    motor.velocity_limit = CONFIG_FOC_SPEED_LIMIT;
    motor.PID_velocity.P = CONFIG_FOC_VELOCITY_P_MILLI / 1000.0f;
    motor.PID_velocity.I = CONFIG_FOC_VELOCITY_I_MILLI / 1000.0f;
    motor.PID_velocity.D = 0;
    motor.LPF_velocity.Tf = 0.01f;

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
    if (!motor.initFOC()) {
        bsp_motor_gate_disable();
        motor.disable();
        std::puts("FOC calibration failed; inspect and reset");
        return;
    }
    command.add('T', on_target, "M0 target (rad/s)");
    command.add('R', on_status, "target and measurements");
    std::puts("ready: T<value> | T (query) | R | ?; echo enabled; use LF endings");
    while (true) {
        motor.loopFOC();
        motor.move(target_value);
        command.run();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
