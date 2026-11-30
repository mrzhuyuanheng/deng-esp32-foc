#include "console_line.hpp"
#include "session.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

struct Received {
    std::vector<foc::CommandKind> commands;
    unsigned discarded = 0;
};

static Received receive(const std::string& bytes) {
    foc::ConsoleLine line;
    Received result;
    for (unsigned char ch : bytes) {
        switch (line.push(ch)) {
        case foc::ConsoleLine::Result::complete:
            result.commands.push_back(foc::parse_command(line.text()).kind);
            break;
        case foc::ConsoleLine::Result::discarded:
            ++result.discarded;
            break;
        default:
            break;
        }
    }
    return result;
}

int main() {
    using foc::CommandKind;
    assert(receive("status").commands.empty());
    assert(receive("status\n").commands == std::vector{CommandKind::status});
    // ESP-IDF monitor defaults to CR for ESP32: Enter must submit the command.
    assert(receive("status\r").commands == std::vector{CommandKind::status});
    for (const auto& ending : {std::string("\r"), std::string("\n"), std::string("\r\n")}) {
        const auto result = receive(ending + "status" + ending + "stop" + ending);
        assert((result.commands == std::vector{CommandKind::status, CommandKind::stop}));
        assert(result.discarded == 0);
        const auto overflow = receive(std::string(96, 'x') + ending + "status" + ending);
        assert(overflow.discarded == 1);
        assert(overflow.commands == std::vector{CommandKind::status});
    }
    const auto invalid = receive("sta\x01tus\rstop\r");
    assert(invalid.discarded == 1);
    assert(invalid.commands == std::vector{CommandKind::stop});
    std::puts("PASS: UART command framing, CR/LF/CRLF, overflow recovery");
}
