#pragma once

// A PPC reservation fails even if another worker has restored the same
// head value (ABA). Comparing just the head loses that information, and a
// losing pop can even read a link after its node has been repurposed.
#if defined(__SWITCH__) || defined(NCAA_POOL_HOST_TEST)
#include <cstdint>
#include <mutex>
#include <atomic>
#if defined(NCAA_POOL_HOST_TEST)
#include <chrono>
#endif

namespace ncaa_pool {
#if defined(NCAA_POOL_HOST_TEST)
inline constexpr double ticks_per_ms = 1e6;
#else
inline constexpr double ticks_per_ms = 19200.0;
#endif
struct alignas(64) Stripe {
    std::mutex lock;
};
// All generated translation units, including localized copies, share this
// array. Collisions only serialize two short leaf functions. No allocation
// or guest callback occurs while the guard is held.
inline Stripe stripes[256]{};
inline std::mutex& lock_for(std::uint32_t head) {
    return stripes[((head >> 2) ^ (head >> 10) ^ (head >> 18)) & 255].lock;
}
inline std::uint64_t ticks() {
#if defined(NCAA_POOL_HOST_TEST)
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
#else
    std::uint64_t t;
    asm volatile("mrs %0, cntpct_el0" : "=r"(t) :: "memory");
    return t;
#endif
}

// TLS only touched for sampled calls and at Swap. Tick units on NX are 1/19.2 MHz.
inline thread_local bool swap_thread = false;
struct alignas(64) Samples {
    std::atomic<std::uint64_t> n{}, acquire{}, held{}, slow{}, worst{};
    void add(std::uint32_t head, std::uint64_t wait, std::uint64_t body) {
        constexpr auto relaxed = std::memory_order_relaxed;
        n.fetch_add(1, relaxed);
        acquire.fetch_add(wait, relaxed);
        held.fetch_add(body, relaxed);
        if (wait >= 192) slow.fetch_add(1, relaxed);
        const auto packed = (wait << 32) | head;
        auto old = worst.load(relaxed);
        while (old < packed && !worst.compare_exchange_weak(old, packed, relaxed)) {}
    }
};
inline Samples samples[2]{};

struct Guard {
    std::mutex& lock;
    std::uint32_t head;
    bool sample;
    std::uint64_t start, acquired;
    Guard(std::uint32_t h, std::uint32_t& remaining)
        : lock(lock_for(h)), head(h), sample(remaining-- == 0) {
        if (sample) [[unlikely]] {
            // Intervals 65..191. Vary the stride to avoid sampling only pushes or pops.
            remaining = 64 + unsigned(ticks() % 127);
            start = ticks();
        }
        // Brief cross-core handoffs can finish before a kernel sleep.
        // Keep the same mutex and blocking fallback for preempted owners.
        if (!lock.try_lock()) [[unlikely]] {
            unsigned retries = 3;
            while (!lock.try_lock()) {
                if (--retries == 0) {
                    lock.lock();
                    break;
                }
            }
        }
        if (sample) [[unlikely]] acquired = ticks();
    }
    Guard(const Guard&) = delete;
    ~Guard() {
        if (!sample) {
            lock.unlock();
            return;
        }
        const auto end = ticks();
        lock.unlock();
        samples[swap_thread].add(head, acquired - start, end - acquired);
    }
};
} // namespace ncaa_pool

// Host scratch 79, outside hook counters 0..63 and kernel slots 64..65.
#define NCAA_SWITCH_POOL(head) ::ncaa_pool::Guard ncaa_pool_guard_switch(head, ctx.host_counters[79])
#else
#include <chrono>
#include <cstdint>
namespace ncaa_pool {
inline constexpr double ticks_per_ms = 1e6;
inline std::uint64_t ticks() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline thread_local bool swap_thread = false;
} // namespace ncaa_pool
#define NCAA_SWITCH_POOL(head) ((void)0)
#endif
