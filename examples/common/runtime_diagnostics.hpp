#pragma once

#include <algorithm>
#include <cstdint>

namespace foc::detail {
// 只在拥有控制对象的任务内累加；打印必须先复制快照。
struct DurationStats
{
    uint64_t count = 0;
    uint64_t total_us = 0;
    int64_t max_us = 0;

    void record(int64_t us)
    {
        ++count;
        total_us += us;
        max_us = std::max(max_us, us);
    }

    uint64_t average_us() const
    {
        return count ? total_us / count : 0;
    }
};

inline bool missed_deadline(uint32_t now, uint32_t previous, uint32_t period)
{
    // 刚好到达下一唤醒tick仍可执行该周期；只有落后才跳过，避免无故降成半速。
    return static_cast<uint32_t>(now - previous) > period;
}
} // namespace foc::detail
