#include "sdkconfig.h"
#include "esp_simplefoc.h"
#include "bsp/esp-bsp.h"
#include "current_sense_settings.hpp"
#include "driver/uart_vfs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cmath>
#include <cstdio>

BLDCMotor motor0(CONFIG_FOC_POLE_PAIRS_M0), motor1(CONFIG_FOC_POLE_PAIRS_M1);
BLDCDriver3PWM driver0(BSP_M0_PWM_A, BSP_M0_PWM_B, BSP_M0_PWM_C);
BLDCDriver3PWM driver1(BSP_M1_PWM_A, BSP_M1_PWM_B, BSP_M1_PWM_C);
AS5600 sensor0(static_cast<i2c_port_t>(BSP_M0_I2C_PORT),
               static_cast<gpio_num_t>(BSP_M0_I2C_SCL),
               static_cast<gpio_num_t>(BSP_M0_I2C_SDA));
AS5600 sensor1(static_cast<i2c_port_t>(BSP_M1_I2C_PORT),
               static_cast<gpio_num_t>(BSP_M1_I2C_SCL),
               static_cast<gpio_num_t>(BSP_M1_I2C_SDA));
const auto sense_settings = foc::idf::current_sense_settings(*bsp_board_get_config());
InlineCurrentSense
    current0(sense_settings.shunt_ohms, sense_settings.gain, BSP_M0_CURRENT_A, BSP_M0_CURRENT_B);
InlineCurrentSense
    current1(sense_settings.shunt_ohms, sense_settings.gain, BSP_M1_CURRENT_A, BSP_M1_CURRENT_B);
BLDCMotor *motors[] = {&motor0, &motor1};
BLDCDriver3PWM *drivers[] = {&driver0, &driver1};
AS5600 *sensors[] = {&sensor0, &sensor1};
InlineCurrentSense *currents[] = {&current0, &current1};
float targets[2] = {0, 0};
Commander command(Serial, '\n', true);

void on_target(char *args)
{
    const float previous = targets[0];
    command.scalar(&targets[0], args);
    if (!std::isfinite(targets[0]) || std::fabs(targets[0]) > 1000.0f) {
        targets[0] = previous;
        std::puts("M0 target rejected: nonfinite or outside configured limit");
    }
}

void on_target1(char *args)
{
    const float previous = targets[1];
    command.scalar(&targets[1], args);
    if (!std::isfinite(targets[1]) || std::fabs(targets[1]) > 1000.0f) {
        targets[1] = previous;
        std::puts("M1 target rejected: nonfinite or outside configured limit");
    }
}

void on_status(char *)
{
    for (unsigned axis = 0; axis < 2; ++axis) {
        const auto& m = *motors[axis];
        std::printf("M%u target=%.6f rad applied=%.6f angle=%.6f rad speed=%.6f rad/s gate=%d\n",
                    axis,
                    static_cast<double>(targets[axis]),
                    static_cast<double>(m.target),
                    static_cast<double>(m.shaft_angle),
                    static_cast<double>(m.shaft_velocity),
                    bsp_motor_gate_is_enabled());
        std::printf("Iq_set=%.6f A Iq=%.6f A Id=%.6f A Uq=%.6f V\n",
                    static_cast<double>(m.current_sp),
                    static_cast<double>(m.current.q),
                    static_cast<double>(m.current.d),
                    static_cast<double>(m.voltage.q));
    }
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
    std::puts("10_dual_position_current: automatic calibration of both axes; rotors may move");
    if (!sense_settings.valid() || CONFIG_FOC_OUTPUT_MV > CONFIG_FOC_BUS_MV / 2 ||
        CONFIG_FOC_ALIGN_MV > CONFIG_FOC_OUTPUT_MV) {
        std::puts("invalid current-sense or voltage configuration");
        return;
    }
    for (unsigned axis = 0; axis < 2; ++axis) {
        auto& sensor = *sensors[axis];
        auto& driver = *drivers[axis];
        auto& motor = *motors[axis];
        auto& current = *currents[axis];
        sensor.init(); // native AS5600 owns this axis's I2C bus
        const float angle = sensor.getSensorAngle();
        if (!std::isfinite(angle) || angle < 0) {
            std::printf("M%u AS5600 failed\n", axis);
            return;
        }
        driver.voltage_power_supply = CONFIG_FOC_BUS_MV / 1000.0f;
        driver.voltage_limit = driver.voltage_power_supply;
        if (!driver.init(static_cast<int>(axis))) {
            std::printf("M%u PWM failed\n", axis);
            return;
        }
        driver.disable();
        motor.linkDriver(&driver);
        motor.linkSensor(&sensor);
        motor.controller = MotionControlType::angle;
        motor.torque_controller = TorqueControlType::foc_current;
        motor.foc_modulation = FOCModulationType::SinePWM;
        motor.voltage_limit = CONFIG_FOC_OUTPUT_MV / 1000.0f;
        motor.voltage_sensor_align = CONFIG_FOC_ALIGN_MV / 1000.0f;
        motor.current_limit = CONFIG_FOC_CURRENT_MA / 1000.0f;
        motor.velocity_limit = CONFIG_FOC_SPEED_LIMIT;
        motor.PID_velocity.P = CONFIG_FOC_VELOCITY_P_MILLI / 1000.0f;
        motor.PID_velocity.I = CONFIG_FOC_VELOCITY_I_MILLI / 1000.0f;
        motor.PID_velocity.D = 0;
        motor.LPF_velocity.Tf = 0.01f;
        motor.P_angle.P = CONFIG_FOC_POSITION_P_MILLI / 1000.0f;
        motor.PID_current_q.P = motor.PID_current_d.P = CONFIG_FOC_CURRENT_P_MILLI / 1000.0f;
        motor.PID_current_q.I = motor.PID_current_d.I = CONFIG_FOC_CURRENT_I_MILLI / 1000.0f;
        motor.PID_current_q.D = motor.PID_current_d.D = 0;
        motor.LPF_current_q.Tf = motor.LPF_current_d.Tf = 0.002f;
        current.linkDriver(&driver);
        if (!current.init()) {
            std::printf("M%u current sense failed\n", axis);
            return;
        }
        if (!std::isfinite(current.offset_ia) || !std::isfinite(current.offset_ib) ||
            current.offset_ia < 0.3f || current.offset_ia > 3.0f || current.offset_ib < 0.3f ||
            current.offset_ib > 3.0f) {
            std::printf("M%u invalid current offsets\n", axis);
            return;
        }
        motor.linkCurrentSense(&current);
        if (!motor.init()) {
            std::printf("M%u motor initialization failed\n", axis);
            return;
        }
        motor.disable(); // both axes must be disabled before enabling their shared supply
    }
    if (bsp_motor_gate_enable(bsp_motor_gate_generation()) != ESP_OK) {
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(20));
    for (unsigned axis = 0; axis < 2; ++axis) {
        auto& motor = *motors[axis];
        motor.enable();
        if (!motor.initFOC()) {
            bsp_motor_gate_disable();
            for (auto *m : motors) {
                m->disable();
            }
            std::printf("M%u calibration failed; shared gate disabled\n", axis);
            return;
        }
        motor.disable(); // only the axis currently calibrating may be enabled
    }
    for (auto *motor : motors) {
        motor->enable();
    }
    command.add('T', on_target, "M0 target (rad)");
    command.add('U', on_target1, "M1 target (rad)");
    command.add('R', on_status, "both axes' targets and measurements");
    std::puts("ready: T<value> M0 | U<value> M1 | R | ?; echo on; use LF endings");
    while (true) {
        for (unsigned axis = 0; axis < 2; ++axis) {
            motors[axis]->loopFOC();
            motors[axis]->move(targets[axis]);
        }
        command.run();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
