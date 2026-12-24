#pragma once
#include <cstdint>
#include <atomic>
namespace ncaa_submission {
// Count only complete submissions on the producer. A replay is indivisible.
// Match the renderer's quarter-frame threshold after the first submission.
inline std::atomic<uint64_t> replayKicks{}, immediateKicks{};
struct Cadence {
    uint64_t frame{}, pending{}, previous{};
    unsigned pieces{};
    void swap() {
        previous=frame;
        frame=pending=pieces=0;
    }
    bool add(unsigned draws, int interval) {
        if (!draws || interval<=0) return false;
        frame+=draws;
        pending+=draws;
        uint64_t threshold=unsigned(interval);
        if (pieces && previous/4>threshold) threshold=previous/4;
        if (pieces>=4 || pending<threshold) return false;
        pending=0;
        ++pieces;
        return true;
    }
};
void replay(uint32_t device, unsigned draws);
}
