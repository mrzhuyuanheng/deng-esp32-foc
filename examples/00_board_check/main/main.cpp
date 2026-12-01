#include "sdkconfig.h"
#include "esp_simplefoc.h"
#include "bsp/esp-bsp.h"
#include "current_sense_settings.hpp"
#include "driver/uart_vfs.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cmath>
#include <cstdio>

// 诊断例程仅创建传感器和 ADC 对象；不创建电机或 PWM 驱动。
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
AS5600 *sensors[] = {&sensor0, &sensor1};
InlineCurrentSense *currents[] = {&current0, &current1};
Commander command(Serial, '\n', true);

void on_status(char *)
{
    for (unsigned axis = 0; axis < 2; ++axis) {
        // 原生单圈角度读失败返回负数；readable 只表示通信成功。
        const float angle = sensors[axis]->getSensorAngle();
        const auto phase = currents[axis]->getPhaseCurrents();
        std::printf(
            "M%u raw_angle=%.6f rad sensor=%s ia=%.6f A ib=%.6f A offsets=%.6f,%.6f V gate=%d\n",
            axis,
            static_cast<double>(angle),
            std::isfinite(angle) && angle >= 0 ? "readable" : "read failed",
            static_cast<double>(phase.a),
            static_cast<double>(phase.b),
            static_cast<double>(currents[axis]->offset_ia),
            static_cast<double>(currents[axis]->offset_ib),
            bsp_motor_gate_is_enabled());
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
    std::puts("00_board_check: shared gate stays OFF; no motor/PWM objects or calibration");
    if (!sense_settings.valid()) {
        std::puts("invalid shunt/gain");
        return;
    }
    for (unsigned axis = 0; axis < 2; ++axis) {
        sensors[axis]->init();
        const float angle = sensors[axis]->getSensorAngle();
        if (!std::isfinite(angle) || angle < 0) {
            std::printf("M%u AS5600 failed\n", axis);
            return;
        }
        // InlineCurrentSense 可在没有 PWM 驱动时初始化 ADC 并测零点。
        // 此处不做需要电机通电的相序/极性校准。
        if (!currents[axis]->init()) {
            std::printf("M%u current sense failed\n", axis);
            return;
        }
    }
    // 仅注册只读查询；没有 T/U 目标命令，也没有任何使能路径。
    command.add('R', on_status, "angles, unaligned phase currents and zero offsets");
    std::puts("ready: R | ?; automatic status each second; no motion commands");
    int64_t last_report = 0;
    while (true) {
        command.run();
        if (esp_timer_get_time() - last_report >= 1000000) {
            on_status(nullptr);
            last_report = esp_timer_get_time();
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
