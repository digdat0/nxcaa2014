#pragma once
#include <atomic>
#include <cstdint>

namespace ncaa_stands {
// 82B02768 supplies section capacity and desired attendance to 82ACC860.
// Keep the complete seat array and let the original placement algorithm
// distribute vacancies. 82AE82A0 already omits empty seats (code 18).
inline uint32_t (*read_crowd_percent)() = nullptr;
constexpr uint32_t attendance(uint32_t wanted, uint32_t capacity, uint32_t pct = 50) {
    if (wanted > capacity || capacity > 0x7fffffffU) return wanted;
    if (pct >= 100) return wanted;
    if (pct == 0) return 0;
    if (wanted <= 16) return wanted;
    const uint32_t scaled = uint32_t((uint64_t(wanted) * pct + 50u) / 100u);
    if (scaled < 16) return 16;
    return scaled > wanted ? wanted : scaled;
}
inline std::atomic<uint64_t> requested{}, reduced{}, staged{};
inline uint32_t populate(uint32_t wanted, uint32_t capacity) {
    const uint32_t pct = read_crowd_percent ? read_crowd_percent() : 50u;
    const auto count = attendance(wanted, capacity, pct);
    if (count != wanted) {
        requested.fetch_add(wanted, std::memory_order_relaxed);
        reduced.fetch_add(count, std::memory_order_relaxed);
    }
    return count;
}
}
