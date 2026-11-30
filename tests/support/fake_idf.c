#include "fake_idf.h"
#include <assert.h>
esp_err_t fake_gpio_config_error, fake_gpio_set_error;
esp_err_t fake_i2c_new_error, fake_i2c_delete_error;
int fake_gpio_levels[40];
unsigned fake_gpio_writes, fake_i2c_new_calls, fake_i2c_delete_calls;
i2c_master_bus_config_t fake_i2c_configs[2];
struct fake_i2c_bus { int port; };
static struct fake_i2c_bus buses[2];
esp_err_t gpio_config(const gpio_config_t *config) {
    assert(config->mode == GPIO_MODE_OUTPUT && config->pin_bit_mask != 0);
    return fake_gpio_config_error;
}
esp_err_t gpio_set_level(gpio_num_t pin, uint32_t level) {
    assert(pin >= 0 && pin < 40);
    ++fake_gpio_writes;
    if (fake_gpio_set_error == ESP_OK) fake_gpio_levels[pin] = (int)level;
    return fake_gpio_set_error;
}
esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t *config, i2c_master_bus_handle_t *out) {
    ++fake_i2c_new_calls;
    assert(config->i2c_port >= 0 && config->i2c_port < 2);
    if (fake_i2c_new_error != ESP_OK) return fake_i2c_new_error;
    fake_i2c_configs[config->i2c_port] = *config;
    *out = &buses[config->i2c_port];
    return ESP_OK;
}
esp_err_t i2c_del_master_bus(i2c_master_bus_handle_t bus) {
    assert(bus == &buses[0] || bus == &buses[1]);
    ++fake_i2c_delete_calls;
    return fake_i2c_delete_error;
}
