#pragma once
#include "ncaa_constant_packet.h"
#include <atomic>

namespace ncaa13 {
constexpr uint16_t opcode = 58;
struct Packet {
    uint64_t address, groups, valid;
    uint32_t size, flags;
};
static_assert(sizeof(Packet)==32);

// Cache only the gather program. Values and inherited pointers belong to this draw.
struct Layout {
    uint64_t key{};
    unsigned count{};
    uint8_t index[64]{};
    bool prepare(uint64_t groups) {
        if (key == groups) return true;
        key = groups;
        count = 0;
        while (groups) {
            unsigned i = std::countl_zero(groups);
            index[count++] = uint8_t(i);
            groups ^= ncaa_constants::bit(i);
        }
        return false;
    }
};
struct Plans {
    Layout slots[128]{};
    unsigned hits{};
    const Layout &get(uint64_t groups) {
        auto &plan = slots[((groups ^ (groups >> 32)) * 0x9e3779b97f4a7c15ULL) >> 57];
        hits += plan.prepare(groups);
        return plan;
    }
};
inline Plans plans; // render thread only
inline std::atomic<uint64_t> skipped{}, saved{};

struct alignas(64) Shadow {
    uint8_t bytes[4096]{};
    uint64_t address{}, valid{};
};

// Return a nonzero byte per changed register. Compare the final GPU words,
// including NaN flushes, and refresh the worker's private copy in one pass.
inline uint32_t update(uint8_t *held, const uint8_t *now, bool known, bool flushNan) {
#if !defined(__aarch64__)
    (void)flushNan;
    if (!known) {
        std::memcpy(held, now, 64);
        return 0xffffffffu;
    }
#else
    // Convert directly into the worker shadow. Avoid rewriting and
    // rereading the command chunk, including on fully invalidated groups.
    auto diff = [&](unsigned i) {
        auto value = vrev32q_u8(vld1q_u8(now+i));
        if (flushNan) {
            auto w=vreinterpretq_u32_u8(value);
            auto mask=vdupq_n_u32(0x7f800000u);
            value=vreinterpretq_u8_u32(vbicq_u32(w,vceqq_u32(vandq_u32(w,mask),mask)));
        }
        auto d = known ? veorq_u8(value, vld1q_u8(held+i)) : vdupq_n_u8(255);
        vst1q_u8(held+i, value);
        return d;
    };
    auto a=diff(0), b=diff(16), c=diff(32), d=diff(48);
    auto pairs=vpmaxq_u8(vpmaxq_u8(a,b),vpmaxq_u8(c,d));
    auto quad=vpmax_u8(vget_low_u8(pairs),vget_high_u8(pairs));
    return vget_lane_u32(vreinterpret_u32_u8(vpmax_u8(quad,quad)),0);
#endif
#if !defined(__aarch64__)
    uint32_t mask=0;
    for (unsigned i=0;i<4;++i)
        if (std::memcmp(held+16*i,now+16*i,16)) mask |= 1u<<(8*i);
    std::memcpy(held,now,64);
    return mask;
#endif
}
struct Stage {
    Shadow buffers[2]{};
    uint64_t omitted{}, trimmed{};
    template<class Push, class Convert>
    void play(uint8_t *p, Push push, Convert convert) {
        Packet h;
        std::memcpy(&h,p,sizeof h);
        p += sizeof h;
        Shadow &s = buffers[(h.flags>>1)&1];
        s.valid = s.address == h.address ? s.valid & h.valid : 0;
        s.address = h.address;
#if !defined(__aarch64__)
        convert(p,64u*std::popcount(h.groups),bool(h.flags&1));
#else
        (void)convert;
#endif
        unsigned start=0,end=0;
        auto flush=[&] {
            if (end>start) push(h.address,h.size,start,s.bytes+start,end-start);
            start=end=0;
        };
        for (auto left=h.groups;left;p+=64) {
            unsigned i=std::countl_zero(left), at=i*64;
            auto bit=ncaa_constants::bit(i);
            left ^= bit;
            auto diff=update(s.bytes+at,p,s.valid & bit,h.flags&1);
            if (!diff) { ++omitted; continue; }
            // Coalesce adjacent changed groups, trimming only the outer edges.
            if (!end || at != ((end+63)&~63u)) {
                flush();
                start=at+16*(std::countr_zero(diff)/8);
                trimmed+=start-at;
            } else {
                trimmed-=at-end;
            }
            end=at+64-16*(std::countl_zero(diff)/8);
            trimmed+=at+64-end;
        }
        flush();
        s.valid |= h.groups;
    }
};
}
