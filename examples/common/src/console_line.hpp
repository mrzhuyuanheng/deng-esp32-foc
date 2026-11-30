#pragma once

#include <cstddef>
#include <cstdint>

namespace foc {

// 与 UART 无关的逐字节组行，便于验证终端换行和超长输入。
class ConsoleLine
{
public:
    enum class Result
    {
        pending,
        complete,
        discarded
    };

    Result push(uint8_t ch)
    {
        // monitor 默认发送 CR；同时接受 LF 和 CRLF，忽略空行避免重复提交。
        if (ch == '\r' || ch == '\n') {
            const auto result = overflow_ ? Result::discarded
                                : length_ ? Result::complete
                                          : Result::pending;
            line_[length_] = 0;
            length_ = 0;
            overflow_ = false;
            return result;
        }
        if (!overflow_) {
            if (ch < 32 || ch > 126 || length_ >= sizeof(line_) - 1) {
                overflow_ = true;
            } else {
                line_[length_++] = static_cast<char>(ch);
            }
        }
        return Result::pending;
    }

    const char *text() const
    {
        return line_;
    }

private:
    char line_[96] = {};
    size_t length_ = 0;
    bool overflow_ = false;
};

} // namespace foc
