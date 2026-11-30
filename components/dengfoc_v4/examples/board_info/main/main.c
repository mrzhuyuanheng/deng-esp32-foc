/*
 * SPDX-FileCopyrightText: 2026 yhzhu
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bsp/esp-bsp.h"
#include <stdio.h>

void app_main(void) {
    ESP_ERROR_CHECK(bsp_motor_gate_init());
    const bsp_board_config_t *board = bsp_board_get_config();
    printf("%s (%s), motor power remains disabled\n", board->name, board->target);
    for (unsigned axis = 0; axis < BSP_MOTOR_AXIS_COUNT; ++axis) {
        ESP_ERROR_CHECK(bsp_i2c_init(axis));
        const bsp_axis_config_t *pins = &board->axes[axis];
        printf("M%u: PWM=%d/%d/%d I2C=%d SDA=%d SCL=%d current=%d/%d\n",
               axis, pins->pwm[0], pins->pwm[1], pins->pwm[2],
               pins->i2c_port, pins->sda, pins->scl, pins->current_adc[0], pins->current_adc[1]);
        ESP_ERROR_CHECK(bsp_i2c_deinit(axis));
    }
    // No PWM/ADC/encoder devices, SimpleFOC objects or control tasks are created.
}
