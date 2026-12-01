#include "example.hpp"
#include "freertos/task.h"
#include <cassert>
#include <cmath>

struct EndLoop
{
};

int main()
{
    foc::ExampleConfig config;
    config.name = "sync-regression";
    config.async_console = false;
    unsigned iterations = 0;
    fake_delay_hook = [&](unsigned ticks) {
        if (ticks != 1) {
            return;
        }
        ++iterations;
        if (iterations == 1) {
            fake_commands.push_back({'T', "0.01\n"});
            fake_commands.push_back({'R', "\n"});
            fake_commands.push_back({'D', "0\n"});
            fake_commands.push_back({'D', "\n"});
        }
        if (iterations == 3) {
            assert(std::fabs(fake_motors[0]->target - 0.01f) < 1e-6f);
            throw EndLoop{};
        }
    };
    try {
        foc::run(config);
    } catch (const EndLoop&) {
    }
    assert(iterations == 3 && fake_aux_tasks.empty());
}
