// Single producer per host thread. Every payload word carries the same sequence
// number so the watchdog can discard torn records without synchronizing workers.
// No allocation, guest memory access, lock, logging or I/O on the event path.
namespace job_trace {
constexpr unsigned Capacity = 2048, MaxThreads = 32;
using Word = std::atomic<uint64_t>;
static_assert(Word::is_always_lock_free);
struct Slot { Word words[6]; };
struct alignas(64) Lane {
    std::atomic<unsigned> guest;
    Slot slots[Capacity];
};
static Lane lanes[MaxThreads]{};
static std::atomic<unsigned> claimed{0};
static Word firstNull{0};
struct Writer {
    unsigned id, sequence, tail;
    uint32_t waitJob, expected, observed;
};
static thread_local Writer writer{};

static void Trigger(uint64_t tick) {
    uint64_t empty = 0;
    firstNull.compare_exchange_strong(empty, tick, std::memory_order_relaxed);
}
} // namespace job_trace

extern "C" [[gnu::noinline]] void NcaaJobEvent(unsigned kind, unsigned guest, unsigned a, unsigned b,
                                               unsigned c, unsigned d) {
    using namespace job_trace;
    auto& w = writer;
    if (kind == 23) { // Poll loop. Record transitions only.
        if (w.waitJob == a && w.expected == b && w.observed == c) return;
        w.waitJob = a;
        w.expected = b;
        w.observed = c;
    }
    if (!w.id) {
        w.id = 1 + claimed.fetch_add(1, std::memory_order_relaxed);
        if (w.id <= MaxThreads) lanes[w.id - 1].guest.store(guest, std::memory_order_relaxed);
    }
    const bool bad = b == 0 && (kind == 5 || (kind >= 8 && kind <= 10));
    if (bad) Trigger(armGetSystemTick());
    if (w.id > MaxThreads) return;
    // Keep the first failure even if the watchdog is a second late.
    if (firstNull.load(std::memory_order_relaxed)) {
        if (w.tail >= 256) return;
        ++w.tail;
    }
    const uint64_t tick = armGetSystemTick();
    auto& slot = lanes[w.id - 1].slots[w.sequence & (Capacity - 1)];
    const uint64_t tag = uint64_t(++w.sequence) << 32;
    // Low 32 bits of the tick in word 0, kind and high bits in word 1.
    slot.words[0].store(tag | uint32_t(tick), std::memory_order_relaxed);
    slot.words[1].store(tag | ((tick >> 32) & 0xffffff) | (uint64_t(kind) << 24), std::memory_order_relaxed);
    slot.words[2].store(tag | a, std::memory_order_relaxed);
    slot.words[3].store(tag | b, std::memory_order_relaxed);
    slot.words[4].store(tag | c, std::memory_order_relaxed);
    slot.words[5].store(tag | d, std::memory_order_relaxed);
}

namespace job_trace {
// Called only by the watchdog after resuming every guest thread.
static void Save(const std::string& trigger, bool stall) {
    static bool savedNull = false;
    static int stalls = 0;
    const uint64_t first = firstNull.load(std::memory_order_relaxed);
    if (trigger.empty() || savedNull || (!first && (!stall || stalls >= 3))) return;
    const unsigned n = claimed.load(std::memory_order_relaxed);
    if (!n) return;
    char name[96];
    const uint64_t now = armGetSystemTick();
    snprintf(name, sizeof(name), "jobs_%s_%llx.bin", first ? "null" : "stall", (unsigned long long)now);
    const std::string path = trigger.substr(0, trigger.size() - strlen("stall_dump")) + name;
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) {
        os::switch_cpu_profiler::WriteLogF("[jobs] cannot open %s\n", path.c_str());
        return;
    }
    const uint64_t header[] = {0x3153424f4a41434eULL, armGetSystemTickFreq(), now, first, n, Capacity};
    bool ok = fwrite(header, sizeof(header), 1, f) == 1;
    uint32_t guests[MaxThreads];
    for (unsigned i = 0; i < MaxThreads; ++i) guests[i] = lanes[i].guest.load(std::memory_order_relaxed);
    ok = ok && fwrite(guests, sizeof(guests), 1, f) == 1;
    static uint32_t block[Capacity][8];
    unsigned total = 0, torn = 0;
    for (unsigned i = 0; i < n && i < MaxThreads && ok; ++i) {
        unsigned used = 0;
        for (auto& slot : lanes[i].slots) {
            auto& row = block[used];
            row[0] = i + 1;
            const uint64_t word = slot.words[0].load(std::memory_order_relaxed);
            row[1] = word >> 32;
            if (!row[1]) continue;
            row[2] = uint32_t(word);
            unsigned j = 1;
            for (; j < 6; ++j) {
                const uint64_t v = slot.words[j].load(std::memory_order_relaxed);
                if (v >> 32 != row[1]) break;
                row[j + 2] = uint32_t(v);
            }
            if (j == 6) ++used;
            else ++torn;
        }
        ok = fwrite(block, sizeof(block[0]), used, f) == used;
        total += used;
    }
    if (fclose(f)) ok = false;
    if (ok && first) savedNull = true;
    if (ok && !first) ++stalls;
    os::switch_cpu_profiler::WriteLogF("[jobs] %s %s, %u events, %u torn skipped, %u threads (limit %u)\n",
        ok ? "saved" : "write failed", name, total, torn, n, MaxThreads);
}
} // namespace job_trace
