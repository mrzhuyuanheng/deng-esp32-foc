#pragma once
#include "esp_err.h"
#include <stddef.h>
typedef struct fake_i2c_bus *i2c_master_bus_handle_t;
#define I2C_CLK_SRC_DEFAULT 0
typedef struct {
    int i2c_port, sda_io_num, scl_io_num, clk_source;
    unsigned glitch_ignore_cnt;
    struct { unsigned enable_internal_pullup; } flags;
} i2c_master_bus_config_t;
esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t *, i2c_master_bus_handle_t *);
esp_err_t i2c_del_master_bus(i2c_master_bus_handle_t);
