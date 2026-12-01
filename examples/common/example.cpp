#include "example.hpp"
#include "example_config.hpp"
#include "motor_runtime.hpp"
#include "command_console.hpp"
#include "sdkconfig.h"
#include "bsp/esp-bsp.h"
#include "driver/uart_vfs.h"
#include "freertos/task.h"
#include <cstdio>

namespace foc {
namespace {
// 入口仅编排模块，不共享电机对象与命令解析器。对象均存活至复位。
struct Application
{
    ExampleConfig config;
    detail::RuntimeExchange exchange;
    bool launched = false;
};

Application& application()
{
    static Application instance;
    return instance;
}

void run_local()
{
    auto& app = application();
    if (!detail::initialize_motors(app.config)) {
        return;
    }
    app.exchange.publish(detail::capture_motor_snapshot());
    if (!detail::start_command_console(app.config, app.exchange)) {
        detail::stop_motors();
        std::puts("console startup failed; shared gate disabled");
        return;
    }
    std::printf("ready: T<value>%s | R | D/D0 | ?; unit=%s; use LF endings\n",
                app.config.axes == 2 ? " | U<value>" : "",
                detail::target_unit(app.config));
    detail::run_control_loop(app.exchange,
                             app.config.async_console ? nullptr : detail::service_command_console);
}

void control_task(void *)
{
    run_local();
    vTaskDelete(nullptr);
}
} // namespace

void run(const ExampleConfig& config)
{
    static_assert(CONFIG_FREERTOS_HZ == 1000, "Set FreeRTOS tick rate to 1000 Hz");
    auto& app = application();
    if (app.launched) {
        std::puts("FOC example already initialized; reset to run again");
        return;
    }
    app.launched = true;
    app.config = config;
    if (bsp_motor_gate_init() != ESP_OK) {
        return;
    }
    // UART在调用方CPU0安装；控制外设在控制任务中初始化。
    Serial.begin(115200);
    uart_vfs_dev_use_driver(0);
    if (!config.async_console) {
        run_local();
        return;
    }
#if CONFIG_FREERTOS_UNICORE
    constexpr int control_core = 0;
#else
    constexpr int control_core = 1;
#endif
    if (xTaskCreatePinnedToCore(
            control_task, "foc_control", 8192, nullptr, 4, nullptr, control_core) != pdPASS) {
        bsp_motor_gate_disable();
        std::puts("control task creation failed; shared gate disabled");
    }
}
} // namespace foc
