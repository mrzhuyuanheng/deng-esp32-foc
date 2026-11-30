#include "bsp/esp-bsp.h"
#include "fake_idf.h"
#include <assert.h>

int main(void) {
    // Start from nonzero levels so missing safe-low writes cannot pass by default.
    for (unsigned i = 0; i < 40; ++i) fake_gpio_levels[i] = 1;
    assert(!bsp_motor_gate_is_enabled());
    assert(bsp_motor_gate_enable(0) == ESP_ERR_INVALID_STATE);
    fake_gpio_config_error = ESP_FAIL;
    assert(bsp_motor_gate_init() == ESP_FAIL);
    assert(!bsp_motor_gate_is_enabled());
    assert(bsp_motor_gate_enable(0) == ESP_ERR_INVALID_STATE);
    fake_gpio_config_error = ESP_OK;
    assert(bsp_motor_gate_init() == ESP_OK);
    assert(fake_gpio_levels[12] == 0);
    const int pwm[] = {32, 33, 25, 26, 27, 14};
    for (unsigned i = 0; i < sizeof(pwm) / sizeof(pwm[0]); ++i)
        assert(fake_gpio_levels[pwm[i]] == 0);

    uint32_t token = bsp_motor_gate_generation();
    assert(bsp_motor_gate_enable(token) == ESP_OK);
    assert(bsp_motor_gate_is_enabled() && fake_gpio_levels[12] == 1);
    unsigned writes = fake_gpio_writes;
    assert(bsp_motor_gate_init() == ESP_OK);
    assert(fake_gpio_writes == writes); // Re-init must not pulse active outputs.
    bsp_motor_gate_emergency_stop();
    assert(!bsp_motor_gate_is_enabled() && fake_gpio_levels[12] == 0);
    assert(bsp_motor_gate_generation() == token + 1);
    assert(bsp_motor_gate_enable(token) == ESP_ERR_INVALID_STATE);
    assert(fake_gpio_levels[12] == 0);
    token = bsp_motor_gate_generation();
    fake_gpio_set_error = ESP_FAIL;
    assert(bsp_motor_gate_enable(token) == ESP_FAIL);
    assert(!bsp_motor_gate_is_enabled());
    fake_gpio_set_error = ESP_OK;
    assert(bsp_motor_gate_enable(token) == ESP_OK);
    bsp_motor_gate_disable();
    assert(!bsp_motor_gate_is_enabled() && fake_gpio_levels[12] == 0);

    assert(bsp_i2c_init(2) == ESP_ERR_INVALID_ARG);
    assert(bsp_i2c_deinit(2) == ESP_ERR_INVALID_ARG);
    assert(bsp_i2c_get_handle(2) == NULL);
    assert(bsp_i2c_get_handle(0) == NULL);
    fake_i2c_new_error = ESP_FAIL;
    assert(bsp_i2c_init(0) == ESP_FAIL);
    assert(bsp_i2c_get_handle(0) == NULL);
    fake_i2c_new_error = ESP_OK;
    assert(bsp_i2c_init(0) == ESP_OK);
    i2c_master_bus_handle_t bus0 = bsp_i2c_get_handle(0);
    unsigned calls = fake_i2c_new_calls;
    assert(bsp_i2c_init(0) == ESP_OK && fake_i2c_new_calls == calls);
    assert(bsp_i2c_get_handle(0) == bus0);
    assert(bsp_i2c_init(1) == ESP_OK);
    assert(bsp_i2c_get_handle(1) != bus0);
    assert(fake_i2c_configs[0].sda_io_num == 19 && fake_i2c_configs[0].scl_io_num == 18);
    assert(fake_i2c_configs[1].sda_io_num == 23 && fake_i2c_configs[1].scl_io_num == 5);
    fake_i2c_delete_error = ESP_ERR_INVALID_STATE; // Bus still has a client.
    assert(bsp_i2c_deinit(0) == ESP_ERR_INVALID_STATE);
    assert(bsp_i2c_get_handle(0) == bus0);
    fake_i2c_delete_error = ESP_OK;
    assert(bsp_i2c_deinit(0) == ESP_OK);
    assert(bsp_i2c_get_handle(0) == NULL);
    calls = fake_i2c_delete_calls;
    assert(bsp_i2c_deinit(0) == ESP_OK && fake_i2c_delete_calls == calls);
    assert(bsp_i2c_get_handle(1) != NULL);
    assert(bsp_i2c_deinit(1) == ESP_OK);
    assert(bsp_i2c_init(0) == ESP_OK);
    assert(bsp_i2c_deinit(0) == ESP_OK);
    return 0;
}
