// Host test. Use -Iapp/src/cpu -Iapp/src/renut_engine/gpu.
#define NCAA_POOL_HOST_TEST
#include "ncaa_pacing.h"
#include "ncaa_constant_packet.h"
#include <cassert>
#include <cstdio>
#include <array>
#include <random>
static int priority = 0x3b;
static bool allow = true;
extern "C" int RexSwitchCurrentThreadPriority() { return priority; }
extern "C" bool RexSwitchSetCurrentThreadPriorityOk(int p) {
    if (!allow) return false;
    priority = p;
    return true;
}
#include "swap_words.inc"
int main() {
    using namespace ncaa_pacing;
    swaps.note();
    assert(!swaps.total);
    {
        Process outer;
        assert(priority == 0x3a);
        { Process inner; assert(depth==2); }
        assert(priority == 0x3a && depth==1);
        for (int i=0;i<128;i++) { JobSample sample; }
    }
    assert(!depth && priority == 0x3b && waits[0].count == 2);
    allow=false;
    { Process test; assert(priority==0x3b); }
    allow=true;
    priority=0x2c;
    { Process test; assert(priority==0x2c); }
    assert(priority==0x2c && sim.boosted==1 && sim.processes==4);
    for(int i=0;i<30;i++) {
        advance(1./30,false);
        swaps.note();
        swaps.note();
    }
    assert(swaps.same==30 && swaps.total==60 && !swaps.multi);
    assert(sim.elapsedNs==999999990);
    advance(1./60,true);
    advance(1./60,false);
    swaps.note();
    assert(swaps.multi==1 && sim.extra==1);
    advance(-1,false);
    advance(__builtin_nan(""),false);
    assert(sim.nonstandard==2);
    using namespace ncaa_constants;
    std::mt19937_64 rng(7);
    std::array<uint8_t,4096+sizeof(Header)> data;
    for (unsigned i=0;i<10000;i++) {
        const uint64_t mask=i==0?0:i<3?~uint64_t(0):rng();
        Header h{333,mask,4096,i%2};
        std::memcpy(data.data(),&h,sizeof h);
        std::array<uint32_t,1024> expected{},out{};
        unsigned pos=sizeof h;
        for(unsigned j=0;j<1024;j++) if(mask&bit(j/16)) {
            uint32_t w=j%7?uint32_t(rng()):0xff800000u;
            expected[j]=h.flush && (w&0x7f800000)==0x7f800000 ? 0 : w;
            for(int shift=24;shift>=0;shift-=8)data[pos++]=uint8_t(w>>shift);
        }
        play(data.data(),[&](uint64_t a,unsigned sz,unsigned off,const uint8_t *src,unsigned bytes){
            assert(a==333 && sz==4096 && off+bytes<=sz && src+bytes<=data.data()+pos);
            std::memcpy(out.data()+off/4,src,bytes);
        },SwapWordsInPlace);
        assert(out==expected);
    }
    puts("Scheduling, simulation time, swap cadence, job sampling and 10000 worker packets passed");
}
