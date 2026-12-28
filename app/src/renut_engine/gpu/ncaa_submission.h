#pragma once
#include <cstdint>
#include <atomic>
namespace ncaa_submission {
// Build 14 cadence: immediate draws only, no replay boundary kicks.
inline std::atomic<uint64_t> immediateKicks{}, boundaryKicks{};
struct Cadence {
    uint64_t frame{}, pending{}, previous{};
    unsigned pieces{};
    void swap() {
        previous = frame;
        frame = pending = pieces = 0;
    }
    bool add(unsigned draws, int interval) {
        if (!draws || interval <= 0) return false;
        frame += draws;
        pending += draws;
        uint64_t threshold = unsigned(interval);
        if (pieces && previous / 4 > threshold) threshold = previous / 4;
        if (pieces >= 4 || pending < threshold) return false;
        pending = 0;
        ++pieces;
        return true;
    }
    bool immediate(int interval) { return add(1, interval); }
};
inline thread_local Cadence cadence;
}
