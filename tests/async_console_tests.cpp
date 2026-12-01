#include "async_console.hpp"
#include <cassert>
#include <cstring>
#include <string>

int main()
{
    using Console = foc::detail::AsyncConsole;
    Console console;
    assert(console.begin());
    Console::Reply reply;
    console.println("T0.03");
    assert(console.receive(reply) && std::strcmp(reply.text, "T0.03\n") == 0);
    for (unsigned i = 0; i < 20; ++i) {
        console.request(Console::Kind::status);
    }
    assert(console.coalesced == 19);
    assert(console.receive(reply) && reply.kind == Console::Kind::status);
    console.request(Console::Kind::status);
    assert(console.receive(reply)); // 消费后可再次请求。
    console.println(std::string(300, 'x').c_str());
    assert(console.dropped == 1); // 超长整行丢弃，不留下残片。
    console.println("good");
    assert(console.receive(reply) && std::strcmp(reply.text, "good\n") == 0);
    for (unsigned i = 0; i < 16; ++i) {
        console.println("queued");
    }
    console.request(Console::Kind::diagnostics);
    assert(console.dropped == 2);
    for (unsigned i = 0; i < 16; ++i) {
        assert(console.receive(reply));
    }
    console.request(Console::Kind::diagnostics);
    assert(console.receive(reply) && reply.kind == Console::Kind::diagnostics);
    console.print("R"); // Commander @3 在回调前写入的前缀。
    console.request(Console::Kind::status);
    assert(console.receive(reply) && std::strcmp(reply.text, "R") == 0);
    console.print("D");
    console.finish_line();
    assert(console.receive(reply) && std::strcmp(reply.text, "D\n") == 0);
    console.println("T0");
    assert(console.receive(reply) && std::strcmp(reply.text, "T0\n") == 0);
    console.end();
}
