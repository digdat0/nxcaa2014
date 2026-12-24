#pragma once
#include <bit>
#include <span>
#include <cstdint>
#include <cstring>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

// One ordered stage command per shader stage, even for disjoint groups.
// Values live inside the chunk. No pointers into mutable guest or replay data.
namespace ncaa_constants {
// D3DBlendOp::Add, destination factor Zero. Whitelist only factors
// independent of the destination, separately for RGB and alpha.
constexpr bool replacesChannel(unsigned word) {
    unsigned v = word & 0x1fff;
    return v <= 1 || (v >= 4 && v <= 7) || (v >= 12 && v <= 15);
}
constexpr bool replacesUnorm(uint32_t blend) {
    return replacesChannel(blend) && replacesChannel(blend >> 16);
}
constexpr uint16_t opcode = 56;
struct Header {
  uint64_t address, groups;
  uint32_t bufferBytes, flush;
};
static_assert(sizeof(Header) == 24);
constexpr uint64_t bit(unsigned group) { return uint64_t(1) << (63 - group); }
constexpr bool touches(uint64_t mask, unsigned first, unsigned count) {
  if (!count) return false;
  if (first >= 256 || count > 256 - first) return true;
  unsigned lo = first / 4, hi = (first + count - 1) / 4;
  return (mask & (~uint64_t(0) >> lo) & (~uint64_t(0) << (63-hi))) != 0;
}
constexpr unsigned payloadBytes(uint64_t mask) { return sizeof(Header) + 64 * std::popcount(mask); }

template<class Push, class Convert>
inline void play(uint8_t* p, Push push, Convert convert) {
  Header h;
  std::memcpy(&h, p, sizeof(h));
  p += sizeof(h);
  // The first seven contiguous runs each have two 2-bit trims, in
  // units of 16 bytes. A zero nibble retains the original dense format.
  unsigned trims = h.flush >> 1;
  if (trims) {
    while (h.groups) {
      const unsigned first=std::countl_zero(h.groups);
      const unsigned count=std::countl_one(h.groups << first);
      const unsigned prefix=(trims & 3)*16, suffix=((trims>>2)&3)*16;
      const unsigned bytes=count*64-prefix-suffix;
      convert(p,bytes,(h.flush & 1)!=0);
      push(h.address,h.bufferBytes,first*64+prefix,p,bytes);
      p+=bytes;
      trims>>=4;
      h.groups &= first+count==64 ? 0 : (~uint64_t(0) >> (first+count));
    }
    return;
  }
  convert(p, 64u * std::popcount(h.groups), h.flush != 0);
  while (h.groups) {
    const unsigned first = std::countl_zero(h.groups);
    const unsigned count = std::countl_one(h.groups << first);
    push(h.address, h.bufferBytes, first * 64, p, count * 64);
    p += count * 64;
    h.groups &= first + count == 64 ? 0 : (~uint64_t(0) >> (first + count));
  }
}

inline bool equalGroup(const uint8_t* a, const uint8_t* b) {
#if defined(__aarch64__)
  // Compare exactly one cache line without a library call per group.
  auto diff = [&](unsigned i) { return veorq_u8(vld1q_u8(a+i), vld1q_u8(b+i)); };
  return vmaxvq_u8(vorrq_u8(vorrq_u8(diff(0), diff(16)), vorrq_u8(diff(32), diff(48)))) == 0;
#else
  return std::memcmp(a,b,64) == 0;
#endif
}

// The source of a new replay can change without any change to the values.
// Only compare groups whose complete 64 bytes are known on the GPU.
template<class Read>
inline uint64_t filter(uint64_t pending, uint64_t valid, const uint8_t* held, Read read) {
  for (uint64_t left = pending & valid; left; left &= left - 1) {
    const unsigned group = 63 - std::countr_zero(left);
    if (equalGroup(held + 64 * group, read(group)))
      pending &= ~bit(group);
  }
  return pending;
}
}
