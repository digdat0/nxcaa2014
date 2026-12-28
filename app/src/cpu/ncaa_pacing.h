#pragma once
#include <atomic>
#include <cstdint>
#include "ncaa_pool.h"

#if defined(__SWITCH__) && !defined(NCAA_POOL_HOST_TEST)
extern "C" int RexSwitchCurrentThreadPriority();
extern "C" bool RexSwitchSetCurrentThreadPriorityOk(int);
extern "C" uint64_t RexSwitchCurrentThreadTicks();
extern "C" unsigned RexSwitchProcessCoreMask();
extern "C" bool RexSwitchSetCurrentThreadCoresWithSystem(int, unsigned);
#else
inline int RexSwitchCurrentThreadPriority() { return -1; }
inline bool RexSwitchSetCurrentThreadPriorityOk(int) { return false; }
inline uint64_t RexSwitchCurrentThreadTicks() { return ncaa_pool::ticks(); }
#endif
namespace ncaa_pacing {
using Counter = std::atomic<uint64_t>;
constexpr auto order = std::memory_order_relaxed;
struct alignas(64) Sim {
    Counter updates{}, elapsedNs{}, nonstandard{}, processes{}, boosted{}, failed{}, processTicks{}, polls{}, extra{};
    Counter serial{};
    Counter swapBoosted{}, swapFailed{}, workersPlaced{}, workersRejected{};
};
inline Sim sim;
inline Counter renders{};
inline thread_local unsigned depth{};
inline Counter placed{}, rejected{};

// Build 16 bounded diagnostics: 1/16 wall-vs-CPU split, 1/16 8352B890 4-phase split,
// and 1/64 lock-free top-callback histograms (zero heap allocations, zero mutexes).
namespace diag16 {
struct alignas(64) Split { Counter n{}, wall{}, cpu{}; };
// 0 = sim Process (82835178), 1 = render view loop (82449228), 2 = render CS acquire (8244C270)
inline Split splits[3];
struct SplitScope {
    Split &slot;
    uint64_t w0{}, c0{};
    SplitScope(unsigned idx, unsigned &seq) : slot(splits[idx]) {
        if ((++seq & 15u) == 0u) {
            w0 = ncaa_pool::ticks();
            c0 = RexSwitchCurrentThreadTicks();
        }
    }
    ~SplitScope() {
        if (!w0) return;
        const uint64_t w1 = ncaa_pool::ticks();
        const uint64_t c1 = RexSwitchCurrentThreadTicks();
        slot.n.fetch_add(1, order);
        slot.wall.fetch_add(w1 - w0, order);
        slot.cpu.fetch_add(c1 >= c0 ? (c1 - c0) : 0, order);
    }
};

struct alignas(64) Phase4 { Counter n{}, enq{}, serial{}, join{}, cleanup{}; };
// Indexed by mask bit: 0=mask1, 1=mask2, 2=mask4, 3=mask8
inline Phase4 phase4[4];
struct Phase4Scope {
    unsigned idx = 4;
    uint64_t t0{}, t1{}, t2{}, t3{};
    Phase4Scope(uint32_t mask) {
        static thread_local unsigned seq[4]{};
        unsigned b = mask == 1 ? 0 : mask == 2 ? 1 : mask == 4 ? 2 : mask == 8 ? 3 : 4;
        if (b < 4 && (++seq[b] & 15u) == 0u) {
            idx = b;
            t0 = t1 = t2 = t3 = ncaa_pool::ticks();
        }
    }
    void afterEnqueue() { if (idx < 4) t1 = t2 = t3 = ncaa_pool::ticks(); }
    void afterSerial()  { if (idx < 4) t2 = t3 = ncaa_pool::ticks(); }
    void afterJoin()    { if (idx < 4) t3 = ncaa_pool::ticks(); }
    ~Phase4Scope() {
        if (idx >= 4) return;
        const uint64_t t4 = ncaa_pool::ticks();
        auto &p = phase4[idx];
        p.n.fetch_add(1, order);
        p.enq.fetch_add(t1 - t0, order);
        p.serial.fetch_add(t2 - t1, order);
        p.join.fetch_add(t3 - t2, order);
        p.cleanup.fetch_add(t4 - t3, order);
    }
};

struct TopEntry {
    std::atomic<uint32_t> key{};
    Counter calls{}, ticks{};
};
struct TopTable {
    static constexpr unsigned kSlots = 32;
    TopEntry slots[kSlots]{};
    void record(uint32_t k, uint64_t dt) {
        if (!k) k = 1u;
        const unsigned start = (k * 2654435761u) >> 27;
        for (unsigned step = 0; step < kSlots - 1; ++step) {
            auto &e = slots[(start + step) & (kSlots - 1)];
            uint32_t cur = e.key.load(order);
            if (cur == k) {
                e.calls.fetch_add(1, order);
                e.ticks.fetch_add(dt, order);
                return;
            }
            if (cur == 0) {
                uint32_t expected = 0;
                if (e.key.compare_exchange_strong(expected, k, order, order) || expected == k) {
                    e.calls.fetch_add(1, order);
                    e.ticks.fetch_add(dt, order);
                    return;
                }
            }
        }
        auto &ov = slots[kSlots - 1];
        ov.key.store(0xFFFFFFFFu, order);
        ov.calls.fetch_add(1, order);
        ov.ticks.fetch_add(dt, order);
    }
};
// 0 = render pass handler (82464DC8 site 4), 1 = serial sim subsystem (834F7688),
// 2 = guest job fn (82A238B0), 3 = render bucket fn (82465E30 site 0)
inline TopTable tables[4];
struct TopScope {
    TopTable &tab;
    uint32_t key;
    uint64_t start{};
    TopScope(unsigned tid, uint32_t k, unsigned &seq) : tab(tables[tid]), key(k) {
        // perf22: reverted perf20 mask 0xE worker pinning (excluding Core 0 piled workers onto Core 2/3,
        // starving Sim 8352B890 by +9 ms/process). Keep default 4-core (0xF) worker affinity.
        if ((++seq & 63u) == 0u) start = ncaa_pool::ticks();
    }
    ~TopScope() {
        if (start) tab.record(key, ncaa_pool::ticks() - start);
    }
};
}  // namespace diag16

struct Process {
    uint64_t start = ncaa_pool::ticks();
    uint64_t cpu0{};
    // Only the in-game simulation Process, and only a normal guest thread.
    // Keep the existing affinity and leave all worker priorities alone.
    bool raised = !depth && RexSwitchCurrentThreadPriority() == 0x3b &&
                  RexSwitchSetCurrentThreadPriorityOk(0x3a);
    Process() {
        static thread_local unsigned splitSeq{};
        if (!depth && (++splitSeq & 15u) == 0u) cpu0 = RexSwitchCurrentThreadTicks();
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
            if (!RexSwitchSetCurrentThreadPriorityOk(0x3b)) ++sim.failed;
            sim.boosted.fetch_add(1, order);
        }
        const uint64_t end = ncaa_pool::ticks();
        sim.processTicks.fetch_add(end - start, order);
        sim.processes.fetch_add(1, order);
        if (cpu0) {
            const uint64_t cpu1 = RexSwitchCurrentThreadTicks();
            auto &sp = diag16::splits[0];
            sp.n.fetch_add(1, order);
            sp.wall.fetch_add(end - start, order);
            sp.cpu.fetch_add(cpu1 >= cpu0 ? (cpu1 - cpu0) : 0, order);
        }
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
// Keep the boost for the entire simulation process. No scheduler calls
// inside guest waits. A short bounded probe burst follows repeated misses (Build 14).
struct JobSample {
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
        // Build 14 behavior: after two consecutive misses let the producer publish
        // completion for 3 probes before contending for the three queues again.
        if (work || !spin) {
            consecutive = remaining = 0;
        } else if (++consecutive >= 2) {
            remaining = 3;
        }
    }
    bool probe() {
        if (!remaining) return false;
        --remaining;
        if (start) ++probes;
        return true;
    }
    ~JobSample() {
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
    // perf22: reverted perf20 Swap 0x3b -> 0x3a boost (equal priority with Sim 0x3a let Swap compete on Core 2).
    // Keep Swap strictly below Sim (0x3b < 0x3a).
    bool raised = false;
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
    ~RenderTimer() {
        if (raised) {
            if (!RexSwitchSetCurrentThreadPriorityOk(0x3b)) sim.swapFailed.fetch_add(1, order);
            sim.swapBoosted.fetch_add(1, order);
        }
        renderTicks.fetch_add(ncaa_pool::ticks()-start,order);
    }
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
