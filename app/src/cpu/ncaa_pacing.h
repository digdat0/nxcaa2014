#pragma once
#include <atomic>
#include <cstdint>
#include "ncaa_pool.h"

extern "C" int RexSwitchCurrentThreadPriority();
extern "C" bool RexSwitchSetCurrentThreadPriorityOk(int);
namespace ncaa_pacing {
using Counter = std::atomic<uint64_t>;
constexpr auto order = std::memory_order_relaxed;
struct alignas(64) Sim {
    Counter updates{}, elapsedNs{}, nonstandard{}, processes{}, boosted{}, failed{}, processTicks{}, polls{}, extra{};
    Counter serial{};
};
inline Sim sim;
inline Counter renders{};
inline thread_local unsigned depth{};
inline thread_local bool ownsBoost{};
inline Counter placed{}, rejected{};
#if defined(__SWITCH__) && !defined(NCAA_POOL_HOST_TEST)
extern "C" unsigned RexSwitchProcessCoreMask();
extern "C" bool RexSwitchSetCurrentThreadCoresWithSystem(int, unsigned);
#endif
struct Process {
    uint64_t start = ncaa_pool::ticks();
    // Only the in-game simulation Process, and only a normal guest thread.
    // Keep the existing affinity and leave all worker priorities alone.
    bool raised = !depth && RexSwitchCurrentThreadPriority() == 0x3b &&
                  RexSwitchSetCurrentThreadPriorityOk(0x3a);
    Process() {
        if (raised) ownsBoost=true;
        ++depth;
#if defined(__SWITCH__) && !defined(NCAA_POOL_HOST_TEST)
        // This guest thread normally has no preferred core. Keep migration
        // possible across all four while steering it away from Swap and render.
        static thread_local bool tried{};
        if (raised && !tried && !ncaa_pool::swap_thread) {
            tried = true;
            if (RexSwitchProcessCoreMask()==15 && RexSwitchSetCurrentThreadCoresWithSystem(2,15))
                ++placed;
            else ++rejected;
        }
#endif
    }
    ~Process() {
        --depth;
        if (raised) {
            ownsBoost=false;
            if (!RexSwitchSetCurrentThreadPriorityOk(0x3b)) ++sim.failed;
            sim.boosted.fetch_add(1, order);
        }
        sim.processTicks.fetch_add(ncaa_pool::ticks()-start, order);
        sim.processes.fetch_add(1, order);
    }
};
// 82835210 converts scaled nanoseconds to seconds. 82B65DC0 adds
// this delta to the double at +24 and increments the word at +32.
inline void advance(double dt, bool extra) {
    if (dt >= 0 && dt <= 1)
        sim.elapsedNs.fetch_add(uint64_t(dt * 1e9 + .5), order);
    else sim.nonstandard.fetch_add(1, order);
    if (extra) sim.extra.fetch_add(1, order);
    sim.updates.fetch_add(1, order);
    sim.serial.fetch_add(1, order);
}
struct alignas(64) WaitStats { Counter count{}, ticks{}, jobs{}, empty{}, jobTicks{}, emptyTicks{}, probes{}; };
inline WaitStats waits[3];
// A boosted simulation thread with no runnable assist can starve the normal
// workers it needs. Relinquish only our scoped boost during sustained misses.
// A successful assist or any exit restores it. Never park a guest worker.
inline Counter donations{}, restored{};
struct JobSample {
    bool donated{};
    void resume() {
#if !defined(NCAA_POOL_HOST_TEST) || defined(NCAA11_TEST)
        if (donated) {
            if (RexSwitchSetCurrentThreadPriorityOk(0x3a)) restored.fetch_add(1,order);
            else sim.failed.fetch_add(1,order);
            donated=false;
        }
#endif
    }
    inline static thread_local unsigned seq{};
    uint64_t start = (++seq & 63) ? 0 : ncaa_pool::ticks();
    uint64_t before{}, productive{}, missed{}, jobs{}, empty{}, probes{};
    unsigned remaining{}, consecutive{};
    void beginAssist() { if (start) before = ncaa_pool::ticks(); }
    void endAssist(bool work, bool spin) {
        if (start) {
            (work ? productive : missed) += ncaa_pool::ticks() - before;
            ++(work ? jobs : empty);
        }
        // After two consecutive misses let the producer publish completion
        // before contending for the three queues again. Never sleep, skip a
        // callback, or defer the guest watchdog after an assist.
        if (work || !spin) {
            consecutive = remaining = 0;
            resume();
        } else if (++consecutive >= 2) {
            remaining = consecutive < 4 ? 3 : consecutive < 8 ? 7 : 15;
#if (defined(__SWITCH__) && !defined(NCAA_POOL_HOST_TEST)) || defined(NCAA11_TEST)
            if (consecutive==8 && ownsBoost && !donated && RexSwitchCurrentThreadPriority()==0x3a &&
                RexSwitchSetCurrentThreadPriorityOk(0x3b)) {
                donated=true;
                donations.fetch_add(1,order);
            }
#endif
        }
    }
    bool probe() {
        if (!remaining) return false;
        --remaining;
        if (start) ++probes;
        return true;
    }
    ~JobSample() {
        resume();
        if (!start) return;
        auto &stats = waits[depth ? 0 : ncaa_pool::swap_thread ? 1 : 2];
        stats.ticks.fetch_add(ncaa_pool::ticks()-start, order);
        stats.jobs.fetch_add(jobs, order);
        stats.empty.fetch_add(empty, order);
        stats.jobTicks.fetch_add(productive, order);
        stats.emptyTicks.fetch_add(missed, order);
        stats.probes.fetch_add(probes, order);
        stats.count.fetch_add(1, order);
    }
};
// One timer per in-game render, no per-draw clock reads. Sites refer to
// the indirect call indices in 8283EED8. Report inclusive wall time.
struct RenderSite { Counter calls{}, ticks{}, target{}; };
inline RenderSite sites[16];
// Distinct slots for every call site in the simulation dispatcher and the
// in-game render dispatcher. Do not include the atomics in child elapsed time.
inline RenderSite phases[128];
struct Phase {
    RenderSite &site;
    uint32_t target;
    uint64_t start;
    Phase(unsigned i,uint32_t t) : site(phases[i]),target(t),start(ncaa_pool::ticks()) {}
    ~Phase() {
        site.ticks.fetch_add(ncaa_pool::ticks()-start,order);
        site.target.store(target,order);
        site.calls.fetch_add(1,order);
    }
};
inline Counter renderTicks{};
struct RenderTimer {
    uint64_t start=ncaa_pool::ticks(), before{};
    unsigned current{};
    void begin(unsigned site, uint32_t target) {
        current=site;
        sites[site].target.store(target,order);
        before=ncaa_pool::ticks();
    }
    void end() {
        auto &s=sites[current];
        s.ticks.fetch_add(ncaa_pool::ticks()-before,order);
        s.calls.fetch_add(1,order);
    }
    ~RenderTimer() { renderTicks.fetch_add(ncaa_pool::ticks()-start,order); }
};
struct Swaps {
    uint64_t last{}, same{}, multi{}, total{};
    void note() {
        const auto now = sim.serial.load(order);
        if (now) {
            ++total;
            same += now == last;
            multi += now - last > 1;
        }
        last = now;
    }
};
inline Swaps swaps; // frame_stats mutex
}
