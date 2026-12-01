#include "serial_console.hpp"
#include <cassert>
#include <string>
#include <vector>

using Console = foc::SerialConsole;

struct Receiver
{
    Console console;
    std::vector<std::string> lines;
    unsigned replies = 0;

    static void line(void *arg, char *text, int64_t)
    {
        auto& self = *static_cast<Receiver *>(arg);
        self.lines.emplace_back(text);
        self.console.println("accepted");
    }

    static void reply(void *arg, Console::Kind)
    {
        ++static_cast<Receiver *>(arg)->replies;
    }
};

int main()
{
    Receiver receiver;
    assert(receiver.console.start(&receiver, Receiver::line, Receiver::reply));
    assert(!receiver.console.start(&receiver, Receiver::line, Receiver::reply));
    auto run_rx = [&] {
        auto *task = fake_aux_tasks.back();
        try {
            task->entry(task->arg);
        } catch (const FakeTaskYield&) {
        }
    };
    auto send = [&](const std::string& bytes) {
        for (auto byte : bytes) {
            fake_uart_rx.push_back(byte);
        }
        run_rx();
    };
    send("T0.");
    assert(receiver.lines.empty());
    send("01\r\nR\n");
    assert((receiver.lines == std::vector<std::string>{"T0.01\n", "R\n"}));
    send(std::string(63, 'x') + "\n");
    send(std::string("T1\0R\n", 5));
    assert(receiver.lines.size() == 2 && receiver.console.rx_errors == 2);
    send(std::string(62, 'x') + "\n");
    assert(receiver.lines.back().size() == 63);
    for (unsigned i = 0; i < 40; ++i) {
        send("T0\n");
    }
    assert(receiver.lines.size() == 43 && receiver.console.dropped > 0);
    // 即使TX未运行、回复队列满，最后命令仍处理。
    assert(receiver.lines.back() == "T0\n");
    fake_dispatch(1);
    receiver.console.post(Console::Kind::status);
    receiver.console.post(Console::Kind::status);
    fake_dispatch(1);
    assert(receiver.replies == 1 && receiver.console.coalesced == 1);
}
