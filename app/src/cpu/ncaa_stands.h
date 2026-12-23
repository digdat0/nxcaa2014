#pragma once
#include <atomic>
#include <cstdint>

namespace ncaa_stands {
// 82B02768 supplies section capacity and desired attendance to 82ACC860.
// Keep the complete seat array and let the original placement algorithm
// distribute vacancies. 82AE82A0 already omits empty seats (code 18).
constexpr uint32_t attendance(uint32_t wanted, uint32_t capacity) {
    if (wanted <= 16 || wanted > capacity || capacity > 0x7fffffffU) return wanted;
    const auto half = (wanted + 1) / 2;
    return half < 16 ? 16 : half;
}
inline std::atomic<uint64_t> requested{}, reduced{}, staged{};
inline uint32_t populate(uint32_t wanted, uint32_t capacity) {
    const auto count = attendance(wanted, capacity);
    if (count != wanted) {
        requested.fetch_add(wanted, std::memory_order_relaxed);
        reduced.fetch_add(count, std::memory_order_relaxed);
    }
    return count;
}
}
