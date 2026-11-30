#pragma once
#include "driver/gpio.h"
#include "driver/i2c_master.h"
extern esp_err_t fake_gpio_config_error, fake_gpio_set_error;
extern esp_err_t fake_i2c_new_error, fake_i2c_delete_error;
extern int fake_gpio_levels[40];
extern unsigned fake_gpio_writes, fake_i2c_new_calls, fake_i2c_delete_calls;
extern i2c_master_bus_config_t fake_i2c_configs[2];
