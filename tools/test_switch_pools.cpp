// Host harness. Include the two generated PPC leaves extracted by test_switch_pools.py.
#define NCAA_POOL_HOST_TEST
#include "../app/src/cpu/ncaa_pool.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <thread>
#include <vector>
#ifdef _MSC_VER
#include <cstdlib>
#define __builtin_bswap32 _byteswap_ulong
#endif

union PPCRegister { uint64_t u64; int64_t s64; uint32_t u32; int32_t s32; };
struct Context { PPCRegister r3, r4, r5, r6, r8; uint32_t host_counters[80]{}; };
thread_local Context c{};
struct PPCXERRegister { bool so; };
struct PPCCRRegister {
    bool eq, so, lt, gt;
    template<class T> void compare(T a, T b, PPCXERRegister) { eq = a == b; }
};
constexpr unsigned head = 128, offset = 12, nodes = 16;
uint32_t words[512]{};
std::atomic<bool> owned[nodes]{};
#define DEFINE_REX_FUNC(f) void f(Context& ctx)
#define REX_FUNC_PROLOGUE()
#define REX_CARD_RUN_DECL_G
#define REX_CARD_FLUSH_G()
#define REX_LEAF_LOCAL(type, local, reg) type local = ctx.reg
#define REX_LEAF_STORE(local, reg) ctx.reg = local
#define REX_INTERLOCKED_SOON(x)
#define REX_LOOP_BARRIER_W()
#define REX_LOOP_BARRIER()
#define REX_RAW_ADDR(a) (&words[(a)/4])
#define REX_LOAD_U32(a) __builtin_bswap32(*REX_RAW_ADDR(a))
#define REX_STORE_U32_C(a,v) *REX_RAW_ADDR(a) = __builtin_bswap32(v)
bool cas(uint32_t *p, uint32_t expected, uint32_t value) {
    return std::atomic_ref<uint32_t>(*p).compare_exchange_strong(expected, value);
}
#define REX_GUEST_CAS_C(a,p,e,v) cas(p,e,v)
#include "pool_leaves.inc"

unsigned node(unsigned i) { return 256 + i * 32; }
void push(unsigned address) {
    c.r3.u32 = head;
    c.r4.u32 = address;
    c.r5.u32 = offset;
    sub_82A22508(c);
}
unsigned pop() {
    c.r3.u32 = head;
    c.r4.u32 = offset;
    sub_82A22528(c);
    return c.r3.u32;
}
int main() {
    ncaa_pool::swap_thread = true;
    // A stale CAS reinstates B even though another worker still owns B.
    push(node(1));
    push(node(0));
    auto old = *REX_RAW_ADDR(head);
    auto next = *REX_RAW_ADDR(node(0) + offset);
    assert(pop() == node(0));
    assert(pop() == node(1));
    push(node(0));
    assert(cas(REX_RAW_ADDR(head), old, next));
    assert(pop() == node(1));
    assert(!pop());
    for (unsigned i = 0; i < nodes; ++i) push(node(i));
    std::vector<std::thread> workers;
    for (int j = 0; j < 8; ++j) workers.emplace_back([] {
        for (int k = 0; k < 100000; ++k) {
            unsigned a = pop(), i = (a - node(0)) / 32;
            assert(i < nodes && a == node(i));
            assert(!owned[i].exchange(true));
            assert(!REX_LOAD_U32(a + offset));
            REX_STORE_U32_C(a + offset, 0x7D8802A6u);
            assert(owned[i].exchange(false));
            push(a);
        }
    });
    for (auto& w : workers) w.join();
    auto n = ncaa_pool::samples[0].n.load();
    assert(n >= 1600000 / 191 && n <= 1600000 / 65 + 8);
    assert(ncaa_pool::samples[1].n == 1);
    assert(uint32_t(ncaa_pool::samples[0].worst.load()) == head);
    for (unsigned j = 0; j < nodes; ++j) {
        unsigned a = pop(), i = (a - node(0)) / 32;
        assert(i < nodes && a == node(i) && !owned[i].exchange(true));
    }
    assert(!pop());
    puts("Reproduced stale CAS. Guarded leaves passed 800000 recycle operations and final inventory.");
}
