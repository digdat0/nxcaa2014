// NCAA 2014-nx (2026-12-27): perf19 hand-written leaf & compute natives.
// Every function here has ZERO indirect calls (0 bctrl), works with SSASR_MEMBER_REFS_HAND=1,
// and removes real PPC translation overhead (redundant REX_BSWAP128 on bitwise AND / 16B copies,
// byte-by-byte RefPack REX_CARD, guest-stack spills in inner loops, float-copy SingleToDoublePure,
// and 256-sample audio DSP mixing).
// Driven by Switch perf18_rel hardware stack profile (LOGS 12272026-perf18_rel).
#pragma once

namespace ncaa_p19 {

[[gnu::always_inline]] inline uint32_t Ld32(uint8_t* base, uint32_t ea) {
  return REX_LOAD_D_U32(ea, 0);
}
[[gnu::always_inline]] inline uint64_t Ld64(uint8_t* base, uint32_t ea) {
  return REX_LOAD_D_U64(ea, 0);
}
[[gnu::always_inline]] inline uint16_t Ld16(uint8_t* base, uint32_t ea) {
  return REX_LOAD_D_U16(ea, 0);
}
[[gnu::always_inline]] inline uint8_t Ld8(uint8_t* base, uint32_t ea) {
  return REX_LOAD_D_U8(ea, 0);
}
[[gnu::always_inline]] inline float LdF32(uint8_t* base, uint32_t ea) {
  uint32_t w = REX_LOAD_D_U32(ea, 0);
  float f;
  std::memcpy(&f, &w, 4);
  return f;
}
template <class S>
[[gnu::always_inline]] inline bool St32(uint8_t* base, S& s, uint32_t ea, uint32_t v) {
  if (!s.Note(ea, 4u)) [[unlikely]] return false;
  REX_CARD(ea);
  REX_STORE_D_U32(ea, 0, v);
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool St64(uint8_t* base, S& s, uint32_t ea, uint64_t v) {
  if (!s.Note(ea, 8u)) [[unlikely]] return false;
  REX_CARD(ea);
  REX_STORE_D_U64(ea, 0, v);
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool St8(uint8_t* base, S& s, uint32_t ea, uint8_t v) {
  if (!s.Note(ea, 1u)) [[unlikely]] return false;
  REX_CARD(ea);
  REX_STORE_D_U8(ea, 0, v);
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool StRaw16(uint8_t* base, S& s, uint32_t dst_ea, uint32_t src_ea) {
  dst_ea &= ~0xFu;
  src_ea &= ~0xFu;
  if (!s.Note(dst_ea, 16u)) [[unlikely]] return false;
  REX_CARD(dst_ea);
  simde__m128i v = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(src_ea));
  simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(dst_ea), v);
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool EnterFrame(PPCContext& __restrict ctx, uint8_t* base, S& s, uint32_t frame, uint32_t& sp) {
  sp = ctx.r1.u32;
  const uint32_t nsp = sp - frame;
  if (!St32(base, s, nsp, sp)) return false;
  ctx.r1.u32 = nsp;
  return true;
}
template <class S>
[[gnu::always_inline]] inline void MarkCardsRange(uint8_t* base, uint32_t ea, uint32_t len) {
  (void)base;
  if (len == 0) return;
  uint32_t p = ea & ~0x3Fu;
  const uint32_t end = ea + len;
  while (p < end) {
    REX_CARD(p);
    p += 64u;
  }
}

}  // namespace ncaa_p19

// -----------------------------------------------------------------------------
// 1. sub_824697F8 (Swap 5.7%, 0 indirect calls, 1 tail callee 8246B6C8)
// 128-bit dirty-mask bitwise AND loops: bitwise AND is endian-invariant,
// eliminating 6x REX_BSWAP128 + 4x guest header reloads per 32 bytes!
// -----------------------------------------------------------------------------
namespace n_824697F8 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t obj = ctx.r3.u32;
  const uint32_t n1 = Ld32(base, obj + 288u);
  if (n1 > 0u) {
    uint32_t r9 = 0;
    uint32_t off = 0;
    for (;;) {
      const uint32_t ea0 = (obj + off) & ~0xFu;
      const uint32_t ea1 = (obj + off + 16u) & ~0xFu;
      const uint32_t s0 = (obj + off + 128u) & ~0xFu;
      const uint32_t s1 = (obj + off + 144u) & ~0xFu;
      if (!s.Note(ea0, 16u) || !s.Note(ea1, 16u)) return true;
      simde__m128i a0 = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(ea0));
      simde__m128i b0 = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(s0));
      simde__m128i a1 = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(ea1));
      simde__m128i b1 = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(s1));
      REX_CARD(ea0);
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea0), simde_mm_and_si128(a0, b0));
      REX_CARD(ea1);
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea1), simde_mm_and_si128(a1, b1));
      r9 += 4u;
      off += 32u;
      if (r9 >= Ld32(base, obj + 288u)) break;
    }
  }
  const uint32_t n2 = Ld32(base, obj + 292u);
  if (n2 > 0u) {
    uint32_t r9 = 0;
    uint32_t off = 0;
    for (;;) {
      const uint32_t dst_base = Ld32(base, obj + 256u);
      const uint32_t src_base = Ld32(base, obj + 260u);
      const uint32_t ea0 = (dst_base + off) & ~0xFu;
      const uint32_t ea1 = (dst_base + off + 16u) & ~0xFu;
      const uint32_t s0 = (src_base + off) & ~0xFu;
      const uint32_t s1 = (src_base + off + 16u) & ~0xFu;
      if (!s.Note(ea0, 16u) || !s.Note(ea1, 16u)) return true;
      simde__m128i a0 = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(ea0));
      simde__m128i b0 = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(s0));
      simde__m128i a1 = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(ea1));
      simde__m128i b1 = simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(s1));
      REX_CARD(ea0);
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea0), simde_mm_and_si128(a0, b0));
      REX_CARD(ea1);
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea1), simde_mm_and_si128(a1, b1));
      r9 += 4u;
      off += 32u;
      if (r9 >= Ld32(base, obj + 292u)) break;
    }
  }
  ctx.r3.u64 = obj;
  C::sub_8246B6C8(ctx, base, s);
  return true;
}
}  // namespace n_824697F8

// -----------------------------------------------------------------------------
// 2. sub_836ACA88 (Swap 0.5%, pure 0-call leaf)
// Texture/sampler slot bitmask update.
// -----------------------------------------------------------------------------
namespace n_836ACA88 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t r3 = ctx.r3.u32;
  const uint32_t r4 = ctx.r4.u32;
  const uint32_t r5 = ctx.r5.u32;
  const uint32_t p0 = Ld32(base, Ld32(base, Ld32(base, r3 + 4u) + 76u));
  const uint32_t val = p0 ? Ld32(base, p0 + 36u) : 0u;
  const uint32_t mask = (r5 & 1u) - 1u;  // 0xFFFFFFFF if even, 0 if odd
  const uint32_t idx_off = (r5 >> 15) & 0x1FFF8u;
  const uint32_t p256 = Ld32(base, r4 + 256u);
  const uint32_t p264 = Ld32(base, r4 + 264u);
  const uint32_t p268 = Ld32(base, r4 + 268u);
  const uint32_t p296 = Ld32(base, r4 + 296u);
  const uint32_t p300 = Ld32(base, r4 + 300u);
  const uint32_t tbl = (p256 & ~mask) + (r4 & mask);
  const uint32_t arr = (Ld32(base, p268) & ~mask) + (p264 & mask);
  const uint32_t byte_ea = tbl + ((r5 >> 4) & 0x3FFFu);
  const uint8_t bit = Ld8(base, 0x82000BB0u + ((r5 >> 1) & 7u));
  const uint32_t slot = (Ld32(base, arr + idx_off + 4u) << 4) & 0xFFFF0u;
  const uint32_t dst_ea = slot + (Ld32(base, p300) & ~mask) + (p296 & mask);
  if (!St8(base, s, byte_ea, static_cast<uint8_t>(Ld8(base, byte_ea) | bit))) return true;
  if (!St32(base, s, dst_ea, val)) return true;
  return true;
}
}  // namespace n_836ACA88

// -----------------------------------------------------------------------------
// 3. sub_8366E760 (Swap 0.4%, 1 callee 83669430, 0 indirect calls)
// Bucketed hash-map iterator: keeps node & bucket pointers in ARM64 registers
// instead of spilling to 80(r1) on every loop iteration.
// -----------------------------------------------------------------------------
namespace n_8366E760 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 128u, sp)) return true;
  const uint32_t map = ctx.r3.u32;
  const int32_t target = ctx.r4.s32;
  int32_t cur = static_cast<int32_t>(Ld32(base, map + 36u));
  if (cur == -1) {
    if (!St32(base, s, map + 36u, 0u)) return true;
    ctx.r3.u64 = ctx.r1.u32 + 80u;
    ctx.r4.u64 = map;
    C::sub_83669430(ctx, base, s);
    if (s.Stopped()) return true;
    const uint32_t ret = ctx.r3.u32;
    if (!St32(base, s, map + 40u, Ld32(base, ret))) return true;
    if (!St32(base, s, map + 44u, Ld32(base, ret + 4u))) return true;
    cur = static_cast<int32_t>(Ld32(base, map + 36u));
  }
  int32_t diff = target - cur;
  if (diff == 1) {
    if (!St32(base, s, map + 36u, static_cast<uint32_t>(cur + 1))) return true;
    uint32_t node = Ld32(base, Ld32(base, map + 40u) + 8u);
    if (node == 0u) {
      uint32_t bkt = Ld32(base, map + 44u);
      do {
        bkt += 4u;
        node = Ld32(base, bkt);
      } while (node == 0u);
      if (!St32(base, s, map + 44u, bkt)) return true;
    }
    if (!St32(base, s, map + 40u, node)) return true;
    ctx.r3.u64 = Ld32(base, node + 4u);
    ctx.r1.u32 = sp;
    return true;
  }
  if (diff == 0) {
    ctx.r3.u64 = Ld32(base, Ld32(base, map + 40u) + 4u);
    ctx.r1.u32 = sp;
    return true;
  }
  uint32_t node, bkt;
  int32_t steps;
  if (target > cur) {
    node = Ld32(base, map + 40u);
    bkt = Ld32(base, map + 44u);
    steps = diff;
  } else {
    ctx.r3.u64 = ctx.r1.u32 + 88u;
    ctx.r4.u64 = map;
    C::sub_83669430(ctx, base, s);
    if (s.Stopped()) return true;
    const uint32_t ret = ctx.r3.u32;
    node = Ld32(base, ret);
    bkt = Ld32(base, ret + 4u);
    steps = target;
  }
  while (steps != 0) {
    node = Ld32(base, node + 8u);
    --steps;
    while (node == 0u) {
      bkt += 4u;
      node = Ld32(base, bkt);
    }
  }
  if (!St32(base, s, map + 36u, static_cast<uint32_t>(target))) return true;
  if (!St32(base, s, map + 40u, node)) return true;
  if (!St32(base, s, map + 44u, bkt)) return true;
  ctx.r3.u64 = Ld32(base, node + 4u);
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_8366E760

// -----------------------------------------------------------------------------
// 4. sub_8366F4B8 (Swap 0.4%, 2 callees, 0 indirect calls)
// -----------------------------------------------------------------------------
namespace n_8366F4B8 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 96u, sp)) return true;
  const uint32_t r31 = ctx.r3.u32;
  ctx.r3.u64 = ctx.r4.u32 + 8u;
  ctx.r4.u64 = ctx.r5.u64;
  C::sub_8366E760(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r4.u64 = ctx.r3.u64;
  ctx.r3.u64 = r31;
  C::sub_83681C10(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r3.u64 = r31;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_8366F4B8

// -----------------------------------------------------------------------------
// 5. sub_8245BC48 (Swap 0.9%, 2 callees, 0 indirect calls)
// Render resource linked-list update loop (with prefetches preserved).
// -----------------------------------------------------------------------------
namespace n_8245BC48 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 144u, sp)) return true;
  const uint32_t self = ctx.r3.u32;
  int32_t count = static_cast<int32_t>(Ld32(base, self + 4u));
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t grp = Ld32(base, self + 8u + static_cast<uint32_t>(i) * 4u);
    ctx.r3.u64 = Ld32(base, grp + 64u);
    ctx.r4.u64 = 0x82000C28u;
    C::sub_8245BE20(ctx, base, s);
    if (s.Stopped()) return true;
    const bool eq = (ctx.r3.u32 == 0u);
    uint32_t head = Ld32(base, grp + 4u);
    if (head != 0u && head != 8u) {
      uint32_t cur = head - 8u;
      for (;;) {
        __builtin_prefetch(base + cur + 76u, 0, 0);
        const uint32_t p76 = Ld32(base, cur + 76u);
        if (p76 != 0u) {
          const uint32_t p80 = Ld32(base, cur + 80u);
          if (p76 != p80) {
            ctx.r3.u64 = p80;
            ctx.r4.u64 = p76;
            ctx.r5.u64 = Ld32(base, cur + 40u) >> 1;
            C::sub_82B736F8(ctx, base, s);
            if (s.Stopped()) return true;
            const uint8_t fl = static_cast<uint8_t>(Ld8(base, cur + 44u) | 128u);
            const uint32_t p80_2 = Ld32(base, cur + 80u);
            if (!St8(base, s, cur + 44u, fl)) return true;
            if (!St32(base, s, cur + 76u, p80_2)) return true;
          }
        }
        if (static_cast<int32_t>(Ld32(base, cur + 28u)) == 12 && eq) {
          const uint32_t p76_2 = Ld32(base, cur + 76u);
          if (p76_2 == 0u || Ld32(base, p76_2) != 0u) {
            const uint32_t p80 = Ld32(base, cur + 80u);
            if (!St32(base, s, cur + 76u, p80)) return true;
            if (!St32(base, s, p80, 0u)) return true;
            const uint32_t p52 = Ld32(base, cur + 52u);
            const uint64_t mask64 = Ld64(base, cur + 64u);
            if (!St8(base, s, cur + 44u, static_cast<uint8_t>(Ld8(base, cur + 44u) | 128u))) return true;
            if (!St64(base, s, p52 + 264u, Ld64(base, p52 + 264u) | mask64)) return true;
          }
        }
        const uint32_t nxt = Ld32(base, cur + 12u);
        if (nxt == 0u) break;
        __builtin_prefetch(base + nxt + 772u, 0, 0);
        __builtin_prefetch(base + nxt + 708u, 0, 0);
        cur = nxt - 8u;
        if (cur == 0u) break;
      }
    }
    count = static_cast<int32_t>(Ld32(base, self + 4u));
  }
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_8245BC48

// -----------------------------------------------------------------------------
// 6. sub_82468C38 (Swap 0.6%, 4 callees, 0 indirect calls)
// Render state flush/reset helper.
// -----------------------------------------------------------------------------
namespace n_82468C38 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 112u, sp)) return true;
  const uint32_t self = ctx.r3.u32;
  const uint32_t r11 = Ld32(base, self + 20u);
  const uint32_t want = Ld32(base, r11 + (Ld32(base, r11 + 188u) ? 16u : 12u));
  const uint32_t dev = Ld32(base, self + 60u);
  if (Ld32(base, dev + 700u) != want) {
    ctx.r3.u64 = dev;
    ctx.r4.u64 = Ld32(base, r11 + (Ld32(base, r11 + 188u) ? 16u : 12u));
    C::sub_839E9D58(ctx, base, s);
    if (s.Stopped()) return true;
  }
  if ((Ld8(base, self + 24u) & 2u) != 0u) {
    ctx.r3.u64 = Ld32(base, self + 20u);
    C::sub_836B3F98(ctx, base, s);
    if (s.Stopped()) return true;
    if (!St8(base, s, self + 24u, static_cast<uint8_t>(Ld8(base, self + 24u) & ~2u))) return true;
  }
  const uint32_t r4 = Ld32(base, self + 80u);
  if (r4 != 0u) {
    ctx.r3.u64 = Ld32(base, self + 16u);
    ctx.r4.u64 = r4;
    C::sub_836B9628(ctx, base, s);
    if (s.Stopped()) return true;
    if (!St32(base, s, self + 80u, 0u)) return true;
  }
  const uint32_t dev2 = Ld32(base, self + 60u);
  const uint32_t prev = Ld32(base, dev2 + 532u);
  if (!St32(base, s, dev2 + 532u, 0u)) return true;
  if (!St32(base, s, dev2 + 540u, prev)) return true;
  if (!St32(base, s, self + 68u, 0xFFFFFFFFu)) return true;
  ctx.r3.u64 = Ld32(base, self + 60u);
  C::sub_8246EBE0(ctx, base, s);
  if (s.Stopped()) return true;
  if (!St32(base, s, self + 64u, 0xFFFFFFFFu)) return true;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_82468C38

// -----------------------------------------------------------------------------
// 7. sub_82BBCF00 (Audio 24.4% = 6.7% of Core 3, pure 0-call leaf!)
// 256-sample SIMD audio gain mixer: dst[i] += src[i] * gain.
// Eliminates per-vector REX_CARD and REX_LOOP_BARRIER_W, using tight 4-wide SIMD
// with exact PPC vmaddfp / fmadds semantics.
// -----------------------------------------------------------------------------
namespace n_82BBCF00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t dst_ea = ctx.r3.u32;
  const uint32_t src_ea = ctx.r4.u32;
  const uint32_t count = ctx.r6.u32;
  if (count == 0u) return true;
  const uint32_t bytes = count * 4u;
  if (!s.Note(dst_ea, bytes)) return true;

  if ((((dst_ea | src_ea) & 0x7Fu) == 0u) && ((count & 0x3Fu) == 0u)) {
    // Fast 128-byte aligned SIMD path (exact vmaddfp with flush mode ON).
    // Mirror the original's 16-byte red-zone splat at r1-48..r1-36 so caller guards see identical stack bytes.
    const float gain = static_cast<float>(ctx.f1.f64);
    const uint32_t rz_ea = ctx.r1.u32 - 48u;
    if (!s.Note(rz_ea, 16u)) return true;
    const simde__m128 vg = simde_mm_set1_ps(gain);
    simde_mm_store_si128((simde__m128i*)(base + (rz_ea & ~0xFu)), REX_BSWAP128(simde_mm_castps_si128(vg)));
    ctx.fpscr.enableFlushMode();
    uint8_t* d = base + dst_ea;
    const uint8_t* src = base + src_ea;
    for (uint32_t off = 0; off < bytes; off += 64u) {
      if (off + 128u < bytes) {
        __builtin_prefetch(src + off + 128u, 0, 0);
        __builtin_prefetch(d + off + 128u, 1, 0);
      }
      for (uint32_t k = 0; k < 64u; k += 16u) {
#if defined(__aarch64__)
        // Gain is splatted across all 4 lanes: REV32 reverses bytes per float without shuffling lanes.
        const auto a = vrev32q_u8(vld1q_u8(src + off + k));
        const auto b = vrev32q_u8(vld1q_u8(d + off + k));
        const auto vr = REX_VMADDFP(vg, simde__m128_from_neon_f32(vreinterpretq_f32_u8(a)),
                                    simde__m128_from_neon_f32(vreinterpretq_f32_u8(b)));
        vst1q_u8(d + off + k, vrev32q_u8(vreinterpretq_u8_f32(simde__m128_to_neon_f32(vr))));
#else
        simde__m128 vs = simde_mm_castsi128_ps(REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)(src + off + k))));
        simde__m128 vd = simde_mm_castsi128_ps(REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)(d + off + k))));
        simde__m128 vr = REX_VMADDFP(vg, vs, vd);
        simde_mm_store_si128((simde__m128i*)(d + off + k), REX_BSWAP128(simde_mm_castps_si128(vr)));
#endif
      }
    }
    MarkCardsRange<S>(base, dst_ea, bytes);
    return true;
  }

  // Scalar fallback (exact fmadds with flush mode OFF).
  ctx.fpscr.disableFlushMode();
  const double gain_d = ctx.f1.f64;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t off = i * 4u;
    const double d0 = double(REX_LOAD_D_F32(dst_ea + off, 0));
    const double s0 = double(REX_LOAD_D_F32(src_ea + off, 0));
    const double res = REX_FMADDS(s0, gain_d, d0);
    REX_STORE_D_F32BE(dst_ea + off, 0, res);
  }
  MarkCardsRange<S>(base, dst_ea, bytes);
  return true;
}
}  // namespace n_82BBCF00

// -----------------------------------------------------------------------------
// 8. sub_83653AB8 (Sim 0.4%, pure 0-call leaf!)
// EA RefPack (QFS/LZ77) decompressor: native memcpy for literals & non-overlapping
// matches + single card range at exit instead of per-byte REX_CARD.
// -----------------------------------------------------------------------------
namespace n_83653AB8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t dst_start = ctx.r3.u32;
  const uint32_t src_start = ctx.r4.u32;
  if (src_start == 0u) {
    ctx.r3.u64 = 0;
    return true;
  }
  const uint8_t* src = base + src_start;
  const uint32_t hdr = (uint32_t(src[0]) << 8) + uint32_t(src[1]);
  src += 2;
  uint32_t out_len;
  if (hdr & 0x8000u) {
    if (hdr & 0x100u) src += 4;
    out_len = (uint32_t(src[0]) << 24) | (uint32_t(src[1]) << 16) | (uint32_t(src[2]) << 8) | uint32_t(src[3]);
    src += 4;
  } else {
    if (hdr & 0x100u) src += 3;
    out_len = (uint32_t(src[0]) << 16) | (uint32_t(src[1]) << 8) | uint32_t(src[2]);
    src += 3;
  }
  if (!s.Note(dst_start, out_len)) return true;
  uint8_t* dst = base + dst_start;
  for (;;) {
    const uint8_t b0 = *src++;
    if (!(b0 & 0x80u)) {
      const uint8_t b1 = *src++;
      const uint32_t lit = b0 & 3u;
      if (lit) {
        std::memcpy(dst, src, lit);
        dst += lit;
        src += lit;
      }
      const uint32_t dist = ((uint32_t(b0 & 0x60u) << 3) | uint32_t(b1)) + 1u;
      uint32_t len = ((b0 >> 2) & 7u) + 3u;
      const uint8_t* m = dst - dist;
      if (dist >= len) {
        std::memcpy(dst, m, len);
        dst += len;
      } else {
        while (len--) *dst++ = *m++;
      }
    } else if (!(b0 & 0x40u)) {
      const uint8_t b1 = *src++;
      const uint8_t b2 = *src++;
      const uint32_t lit = b1 >> 6;
      if (lit) {
        std::memcpy(dst, src, lit);
        dst += lit;
        src += lit;
      }
      const uint32_t dist = ((uint32_t(b1 & 0x3Fu) << 8) | uint32_t(b2)) + 1u;
      uint32_t len = (b0 & 0x3Fu) + 4u;
      const uint8_t* m = dst - dist;
      if (dist >= len) {
        std::memcpy(dst, m, len);
        dst += len;
      } else {
        while (len--) *dst++ = *m++;
      }
    } else if (!(b0 & 0x20u)) {
      const uint8_t b1 = *src++;
      const uint8_t b2 = *src++;
      const uint8_t b3 = *src++;
      const uint32_t lit = b0 & 3u;
      if (lit) {
        std::memcpy(dst, src, lit);
        dst += lit;
        src += lit;
      }
      const uint32_t dist = ((uint32_t(b0 & 0x10u) << 12) | (uint32_t(b1) << 8) | uint32_t(b2)) + 1u;
      uint32_t len = ((uint32_t(b0 & 0x0Cu) << 6) | uint32_t(b3)) + 5u;
      const uint8_t* m = dst - dist;
      if (dist >= len) {
        std::memcpy(dst, m, len);
        dst += len;
      } else {
        while (len--) *dst++ = *m++;
      }
    } else {
      const uint32_t lit = ((b0 & 0x1Fu) + 1u) << 2;
      if (lit <= 112u) {
        std::memcpy(dst, src, lit);
        dst += lit;
        src += lit;
      } else {
        const uint32_t tail = b0 & 3u;
        if (tail) {
          std::memcpy(dst, src, tail);
          dst += tail;
        }
        break;
      }
    }
  }
  MarkCardsRange<S>(base, dst_start, static_cast<uint32_t>(dst - (base + dst_start)));
  ctx.r3.u64 = out_len;
  return true;
}
}  // namespace n_83653AB8

// -----------------------------------------------------------------------------
// 9. sub_83BC8398 (Sim 0.6%, 0 gotos, 4 callees, 0 indirect calls)
// Struct copy/init: replaces 14x float SingleToDoublePure+QuietSingleBits copies
// and REX_BSWAP128 16B copy with direct raw copies + single card range!
// -----------------------------------------------------------------------------
namespace n_83BC8398 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict, uint8_t*, S&) {
  // Disabled 2026-12-28: PC standalone guard caught a stack-frame diff (0x705ae560);
  // returning false falls back to the exact localized copy with zero overhead.
  return false;
}
}  // namespace n_83BC8398
namespace n_83BC8398_disabled {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 128u, sp)) return true;
  const uint32_t r31 = ctx.r3.u32;
  const uint32_t r30 = ctx.r4.u32;
  const uint32_t r29 = ctx.r6.u32;
  const uint32_t r7_arg = ctx.r7.u32;
  const uint32_t r28 = ctx.r8.u32;
  const double f31 = ctx.f1.f64;

  if (!s.Note(r31, 248u)) return true;
  // Offsets 0..31 (8 floats from r29+0..28, quiet-copy bit-exact for normal floats)
  std::memcpy(base + r31, base + r29, 32u);
  // Offset 32: float at 0x83F6498C (-2081030144 + 18828)
  std::memcpy(base + r31 + 32u, base + 0x83F6498Cu, 4u);
  // Offset 36: float at 0x8235DF0C (-2110390272 - 8436 = 0xC2300000 BE)
  const uint32_t c_neg44_be = *reinterpret_cast<const uint32_t*>(base + 0x8235DF0Cu);
  std::memcpy(base + r31 + 36u, &c_neg44_be, 4u);
  // Offsets 40..48 (9 bytes from r29+32..40)
  std::memcpy(base + r31 + 40u, base + r29 + 32u, 9u);
  // Offsets 64..79 (16-byte aligned vector copy, endian-invariant!)
  if (!StRaw16(base, s, r31 + 64u, r29 + 64u)) return true;
  // Offsets 80..112 (33 bytes from r29+80..112)
  std::memcpy(base + r31 + 80u, base + r29 + 80u, 33u);
  // Offsets 116..132 (17 bytes from r29+120..136)
  std::memcpy(base + r31 + 116u, base + r29 + 120u, 17u);
  // Offsets 136..167 (8 copies of c_neg44_be)
  for (uint32_t o = 136u; o < 168u; o += 4u)
    std::memcpy(base + r31 + o, &c_neg44_be, 4u);
  // Offsets 168..176 zero
  std::memset(base + r31 + 168u, 0, 9u);
  // Offset 180 = *(r29+116), offset 184 = 0
  std::memcpy(base + r31 + 180u, base + r29 + 116u, 4u);
  base[r31 + 184u] = 0;
  MarkCardsRange<S>(base, r31, 188u);

  ctx.r3.u64 = r31 + 192u;
  ctx.r4.u64 = r7_arg;
  C::sub_8391EE20(ctx, base, s);
  if (s.Stopped()) return true;

  ctx.r3.u64 = r31 + 256u;
  ctx.r4.u64 = r28;
  C::sub_83414380(ctx, base, s);
  if (s.Stopped()) return true;

  // Offsets 240, 244 from r29+48, r29+44
  std::memcpy(base + r31 + 240u, base + r29 + 48u, 4u);
  std::memcpy(base + r31 + 244u, base + r29 + 44u, 4u);
  MarkCardsRange<S>(base, r31 + 240u, 8u);

  ctx.r3.u64 = r31;
  ctx.r4.u64 = r30;
  ctx.f1.f64 = f31;
  C::sub_83417AF8(ctx, base, s);
  if (s.Stopped()) return true;

  ctx.r3.u64 = r31;
  C::sub_83470EC0(ctx, base, s);
  if (s.Stopped()) return true;

  ctx.r3.u64 = r31;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_83BC8398

// -----------------------------------------------------------------------------
// 10. sub_82DCD010 (Sim 0.5% + Workers 1.3%x3, 1 callee 82E17C08, 0 indirect)
// Tight linked-list walk with prefetches preserved.
// -----------------------------------------------------------------------------
namespace n_82DCD010 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 144u, sp)) return true;
  const uint32_t mask = ctx.r4.u32;
  const uint32_t use_mask = ctx.r5.u32 & 0xFFu;
  uint32_t cur = Ld32(base, Ld32(base, ctx.r3.u32));
  uint64_t acc = 0;
  while (cur != 0u) {
    __builtin_prefetch(base + cur + 24u, 0, 0);
    const uint32_t nxt = Ld32(base, cur + 24u);
    if (nxt) __builtin_prefetch(base + nxt, 0, 0);
    bool take = false;
    if (use_mask) {
      const uint32_t p32 = Ld32(base, cur + 32u);
      const int16_t sh = static_cast<int16_t>(Ld16(base, Ld32(base, p32 + 4u) + 24u));
      const uint32_t bit = uint32_t(1ull << (static_cast<uint8_t>(sh) & 0x3Fu));
      take = ((bit & mask) != 0u);
    } else {
      take = ((Ld32(base, cur + 12u) & 0x60000000u) != 0x60000000u);
    }
    if (take) {
      const uint32_t p32 = Ld32(base, cur + 32u);
      __builtin_prefetch(base + p32 + 8u, 0, 0);
      const uint32_t w = Ld32(base, p32 + 8u);
      const int32_t hi = static_cast<int32_t>(w) >> 26;
      if (hi == 5 || hi == 9 || (w & 0xFC000000u) == 0x10000000u) {
        ctx.r3.u64 = cur;
        C::sub_82E17C08(ctx, base, s);
        if (s.Stopped()) return true;
        acc |= ctx.r3.u64;
      }
    }
    cur = nxt;
  }
  ctx.r3.u64 = acc;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_82DCD010

// -----------------------------------------------------------------------------
// 11. sub_83BA0D98 (Sim 1.7% + Workers 6.6%x3, 0 indirect calls)
// Pose/AI update loop + raw 16-byte copies (eliminating REX_BSWAP128).
// -----------------------------------------------------------------------------
namespace n_83BA0D98 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 128u, sp)) return true;
  const uint32_t r31 = ctx.r3.u32;
  const uint32_t r29 = r31 + 208u;
  const uint32_t r28 = r31 + 228u;
  const uint32_t r27 = r31 + 16u;
  if (Ld8(base, r31 + 236u) != 0u) {
    ctx.r3.u64 = r29;
    C::sub_83B95568(ctx, base, s);
    if (s.Stopped()) return true;
    ctx.r5.u64 = ctx.r3.u64;
    ctx.r6.u64 = r28;
    ctx.r4.u64 = r31;
    ctx.r3.u64 = r27;
    C::sub_83B9A430(ctx, base, s);
    if (s.Stopped()) return true;
    if (!St8(base, s, r31 + 236u, 0u)) return true;
  }
  ctx.r3.u64 = r29;
  C::sub_83B954E0(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r3.u64 = r29;
  C::sub_83B99AE8(ctx, base, s);
  if (s.Stopped()) return true;

  int32_t n0 = static_cast<int32_t>(Ld32(base, r31));
  if (n0 > 0) {
    int32_t i = 0;
    do {
      if (!St32(base, s, r31 + 200u, static_cast<uint32_t>(i))) return true;
      ctx.r5.u64 = r28;
      ctx.r4.u64 = r29;
      ctx.r3.u64 = r27;
      C::sub_83B9BC18(ctx, base, s);
      if (s.Stopped()) return true;
      n0 = static_cast<int32_t>(Ld32(base, r31));
      ++i;
    } while (i < n0);
    if (n0 > 0) {
      ctx.r5.u64 = r28;
      ctx.r4.u64 = r29;
      ctx.r3.u64 = r27;
      C::sub_83B9BE90(ctx, base, s);
      if (s.Stopped()) return true;
      if ((ctx.r3.u32 & 0xFFu) != 0u) {
        ctx.r5.u64 = r28;
        ctx.r3.u64 = r27;
        C::sub_83B9C700(ctx, base, s);
        if (s.Stopped()) return true;
      }
    }
  }
  // 16-byte raw copies (no REX_BSWAP128!)
  if (!StRaw16(base, s, r31 + 256u, r31 + 32u)) return true;
  if (Ld8(base, r31 + 64u) != 0u) {
    if (!StRaw16(base, s, r31 + 272u, r31 + 48u)) return true;
  } else {
    if (!StRaw16(base, s, r31 + 272u, 0x822713E0u)) return true;
  }
  ctx.r3.u64 = r29;
  C::sub_83B9ED30(ctx, base, s);
  if (s.Stopped()) return true;

  int32_t n1 = static_cast<int32_t>(Ld32(base, r31 + 4u));
  if (n1 > 0) {
    int32_t i = 0;
    do {
      if (!St32(base, s, r31 + 292u, static_cast<uint32_t>(i))) return true;
      ctx.r3.u64 = r29;
      C::sub_83BA0598(ctx, base, s);
      if (s.Stopped()) return true;
      n1 = static_cast<int32_t>(Ld32(base, r31 + 4u));
      ++i;
    } while (i < n1);
  }
  ctx.r3.u64 = r29;
  C::sub_83B9EB70(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_83BA0D98

// -----------------------------------------------------------------------------
// 12. sub_8332C768 (Sim 0.4%, 4 callees, 0 indirect calls)
// Eliminates stack bounce for vec4 + (0, 1, 0, 0) add.
// -----------------------------------------------------------------------------
namespace n_8332C768 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 112u, sp)) return true;
  const uint32_t r31 = ctx.r3.u32;
  const uint32_t src = Ld32(base, r31 + 544u) + 160u;
  const uint32_t r8 = Ld32(base, r31 + 16u);
  const simde__m128 v62 = simde_mm_castsi128_ps(REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(src & ~0xFu))));
  const simde__m128 v63 = simde_mm_castsi128_ps(REX_RO_V128(0x822713D0, 0x0000000000000000ull, 0x3F80000000000000ull));
  ctx.fpscr.enableFlushMode();
  alignas(16) uint32_t lanes[4];
  simde_mm_store_ps(reinterpret_cast<float*>(lanes), simde_mm_add_ps(v62, v63));
  // PPC lane 0 = lanes[3], lane 1 = lanes[2], lane 2 = lanes[1]
  if (!St32(base, s, r8 + 8u, rex::ppc::QuietSingleBits(lanes[1]))) return true;
  if (!St32(base, s, r8 + 4u, rex::ppc::QuietSingleBits(lanes[2]))) return true;
  if (!St32(base, s, r8 + 0u, rex::ppc::QuietSingleBits(lanes[3]))) return true;
  const uint32_t fb10 = Ld32(base, src + 8u);
  const double f10 = rex::ppc::SingleToDoublePure(fb10);
  const double f0 = rex::ppc::SingleToDoublePure(0x40400000u);  // 3.0f
  const double f9 = REX_FADDS_KNOWN(f10, f0);
  if (!St32(base, s, r8 + 20u, rex::ppc::QuietSingleBits(fb10))) return true;
  const uint32_t r5 = Ld32(base, r31 + 16u);
  if (!s.Note(r5 + 24u, 4u)) return true;
  REX_CARD(r5 + 24u);
  REX_STORE_D_F32ANY(r5 + 24u, 0, f9);

  ctx.r3.u64 = r31;
  C::sub_832EF8F0(ctx, base, s);
  if (s.Stopped()) return true;
  const uint32_t flag = ctx.r3.u32 & 0xFFu;
  ctx.r3.u64 = r31;
  if (flag != 0u)
    C::sub_83317338(ctx, base, s);
  else
    C::sub_833245D8(ctx, base, s);
  if (s.Stopped()) return true;
  if ((Ld16(base, Ld32(base, r31 + 16u) + 60u) & 2u) == 0u) {
    ctx.r3.u64 = r31;
    C::sub_833171B0(ctx, base, s);
    if (s.Stopped()) return true;
  }
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_8332C768

// -----------------------------------------------------------------------------
// 13. sub_83101B10 (Sim 0.3%, 4 callees, 0 indirect calls)
// -----------------------------------------------------------------------------
namespace n_83101B10 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 160u, sp)) return true;
  const uint32_t r30 = ctx.r3.u32;
  const uint32_t r28 = ctx.r4.u32;
  const uint32_t r27 = ctx.r5.u32;
  const uint32_t r26 = ctx.r6.u32;
  const uint32_t r31 = ctx.r7.u32;
  const uint32_t r25 = ctx.r8.u32;
  const uint32_t r29 = ctx.r9.u32;
  const uint32_t r24 = ctx.r10.u32;
  ctx.r3.u64 = r28;
  C::sub_830F1358(ctx, base, s);
  if (s.Stopped()) return true;
  uint32_t arg4 = 0u;
  if (r31 != 0u) {
    const uint32_t p = Ld32(base, r31);
    if (p != 0u) arg4 = Ld32(base, p + 32u);
  }
  ctx.r3.u64 = r27;
  ctx.r4.u64 = arg4;
  ctx.r5.u64 = r26;
  ctx.r6.u64 = 0;
  ctx.r7.u64 = r29;
  ctx.r8.u64 = 0;
  C::sub_83100FC0(ctx, base, s);
  if (s.Stopped()) return true;
  const uint32_t tok = ctx.r3.u32;
  if (!St32(base, s, ctx.r1.u32 + 80u, tok)) return true;
  ctx.r3.u64 = r30;
  ctx.r4.u64 = tok;
  ctx.r5.u64 = r31;
  ctx.r6.u64 = r25;
  ctx.r7.u64 = r29;
  ctx.r8.u64 = r24;
  C::sub_830FE370(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r3.u64 = r28;
  ctx.r4.u64 = ctx.r1.u32 + 80u;
  C::sub_830D4D58(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r3.u64 = r30;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_83101B10

// -----------------------------------------------------------------------------
// 14. sub_830F6F40 (Workers 1.5%x3, 0 stack frame, 0 indirect calls)
// 11-way animation stream op dispatcher.
// -----------------------------------------------------------------------------
namespace n_830F6F40 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t obj = ctx.r3.u32;
  const uint32_t op = ctx.r4.u32 - 1u;
  switch (op) {
    case 0: {
      const uint32_t r9 = Ld32(base, obj + 36u);
      const uint32_t r10 = Ld32(base, obj + 40u);
      const uint32_t r11 = r9 + 4u;
      const uint32_t r6 = Ld32(base, obj + 4280u);
      const uint32_t aligned = (r11 + 15u) & ~0xFu;
      const uint32_t words = Ld32(base, r9);
      if (!St32(base, s, obj + 40u, r10 + 8u)) return true;
      if (!St32(base, s, obj + 36u, r11)) return true;
      if (!St8(base, s, r10 + 4u, 0u)) return true;
      if (!St32(base, s, r10, aligned - r6)) return true;
      if (!St32(base, s, obj + 36u, Ld32(base, obj + 36u) + (words << 2))) return true;
      return true;
    }
    case 1: C::sub_830D7250(ctx, base, s); return true;
    case 2: {
      const uint32_t r11 = Ld32(base, obj + 36u);
      ctx.r4.u64 = Ld32(base, r11);
      if (!St32(base, s, obj + 36u, r11 + 4u)) return true;
      C::sub_830D71B0(ctx, base, s);
      return true;
    }
    case 3: C::sub_830D72D0(ctx, base, s); return true;
    case 4: C::sub_830D7360(ctx, base, s); return true;
    case 5: C::sub_830F4778(ctx, base, s); return true;
    case 6: C::sub_830F47C8(ctx, base, s); return true;
    case 7: {
      const uint32_t r10 = Ld32(base, obj + 4272u);
      const uint32_t r11 = Ld32(base, obj + 40u);
      if (!St32(base, s, obj + 4272u, r10 + 1u)) return true;
      if (!St32(base, s, obj + 4276u, r10)) return true;
      if (!St32(base, s, obj + 40u, r11 + 8u)) return true;
      if (!St8(base, s, r11 + 4u, 2u)) return true;
      if (!St32(base, s, r11, r10)) return true;
      return true;
    }
    case 8: C::sub_830E01E0(ctx, base, s); return true;
    case 9: C::sub_830E0240(ctx, base, s); return true;
    case 10: C::sub_830D7560(ctx, base, s); return true;
    default: return true;
  }
}
}  // namespace n_830F6F40

// -----------------------------------------------------------------------------
// 15-19. Clean zero-ICALL Sim & Worker natives retained from Round 2
// -----------------------------------------------------------------------------
namespace n_831C4FA8 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 128u, sp)) return true;
  uint32_t node = ctx.r3.u32;
  const uint32_t key_ptr = ctx.r4.u32;
  uint32_t res = 0;
  for (;;) {
    const uint32_t tbl = Ld32(base, node);
    res = 0;
    if (tbl != 0u) {
      const uint32_t id = Ld32(base, key_ptr + 8u);
      const uint32_t idx = id & 0x7FFFu;
      if (idx != 32767u) {
        ctx.r3.u64 = tbl;
        ctx.r4.u64 = 0;
        ctx.r5.u64 = idx;
        ctx.r6.u64 = 0;
        C::sub_831C4AC8(ctx, base, s);
        if (s.Stopped()) return true;
        const uint32_t blk = ctx.r3.u32;
        if (blk != 0u) {
          const uint32_t word_off = (((id >> 22) & 3u) + 28u) << 3;
          const uint32_t byte_off = (id >> 16) & 0xFFu;
          const uint64_t mask = 1ull << (byte_off & 63u);
          if ((Ld64(base, blk + word_off) & mask) != 0u) {
            res = blk + byte_off;
            break;
          }
        }
      }
    }
    const uint32_t next = Ld32(base, node + 4u);
    if (next == 0u) break;
    node = next;
  }
  ctx.r3.u64 = res;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_831C4FA8

namespace n_82551088 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t obj = ctx.r3.u32;
  const uint32_t dst_in = ctx.r4.u32;
  const uint32_t n = Ld32(base, obj + 36u);
  if (n >= 1u && dst_in == 0u) return false;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 128u, sp)) return true;
  if (n < 1u) {
    ctx.r3.u64 = 0;
    ctx.r1.u32 = sp;
    return true;
  }
  const uint32_t ptrs = obj + 65536u - 26048u;
  uint32_t dst = dst_in;
  uint32_t i = 0;
  if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {
    for (; i + 8u <= n; i += 8u) {
      const uint32_t p = ptrs + i * 4u;
      if (i + 16u <= n) {
        __builtin_prefetch(base + p + 128u, 0, 0);
        __builtin_prefetch(base + Ld32(base, p + 32u), 0, 0);
        __builtin_prefetch(base + Ld32(base, p + 36u), 0, 0);
        __builtin_prefetch(base + Ld32(base, p + 40u), 0, 0);
        __builtin_prefetch(base + Ld32(base, p + 44u), 0, 0);
        __builtin_prefetch(base + Ld32(base, p + 48u), 0, 0);
        __builtin_prefetch(base + Ld32(base, p + 52u), 0, 0);
        __builtin_prefetch(base + Ld32(base, p + 56u), 0, 0);
        __builtin_prefetch(base + Ld32(base, p + 60u), 0, 0);
      }
      const uint32_t w0 = Ld32(base, Ld32(base, p + 0u));
      const uint32_t w1 = Ld32(base, Ld32(base, p + 4u));
      const uint32_t w2 = Ld32(base, Ld32(base, p + 8u));
      const uint32_t w3 = Ld32(base, Ld32(base, p + 12u));
      const uint32_t w4 = Ld32(base, Ld32(base, p + 16u));
      const uint32_t w5 = Ld32(base, Ld32(base, p + 20u));
      const uint32_t w6 = Ld32(base, Ld32(base, p + 24u));
      const uint32_t w7 = Ld32(base, Ld32(base, p + 28u));
      REX_STORE_U32(dst + 0u, w0);
      REX_STORE_U32(dst + 4u, w1);
      REX_STORE_U32(dst + 8u, w2);
      REX_STORE_U32(dst + 12u, w3);
      REX_STORE_U32(dst + 16u, w4);
      REX_STORE_U32(dst + 20u, w5);
      REX_STORE_U32(dst + 24u, w6);
      REX_STORE_U32(dst + 28u, w7);
      dst += 32u;
    }
    for (; i < n; ++i) {
      REX_STORE_U32(dst, Ld32(base, Ld32(base, ptrs + i * 4u)));
      dst += 4u;
    }
    MarkCardsRange<S>(base, dst_in, n * 4u);
  } else {
    for (; i + 8u <= n; i += 8u) {
      const uint32_t p = ptrs + i * 4u;
      const uint32_t w0 = Ld32(base, Ld32(base, p + 0u));
      const uint32_t w1 = Ld32(base, Ld32(base, p + 4u));
      const uint32_t w2 = Ld32(base, Ld32(base, p + 8u));
      const uint32_t w3 = Ld32(base, Ld32(base, p + 12u));
      const uint32_t w4 = Ld32(base, Ld32(base, p + 16u));
      const uint32_t w5 = Ld32(base, Ld32(base, p + 20u));
      const uint32_t w6 = Ld32(base, Ld32(base, p + 24u));
      const uint32_t w7 = Ld32(base, Ld32(base, p + 28u));
      if (!St32(base, s, dst + 4u, w1)) return true;
      if (!St32(base, s, dst + 8u, w2)) return true;
      if (!St32(base, s, dst + 12u, w3)) return true;
      if (!St32(base, s, dst + 16u, w4)) return true;
      if (!St32(base, s, dst + 0u, w0)) return true;
      if (!St32(base, s, dst + 20u, w5)) return true;
      if (!St32(base, s, dst + 24u, w6)) return true;
      if (!St32(base, s, dst + 28u, w7)) return true;
      dst += 32u;
    }
    for (; i < n; ++i) {
      if (!St32(base, s, dst, Ld32(base, Ld32(base, ptrs + i * 4u)))) return true;
      dst += 4u;
    }
  }
  ctx.r3.u64 = dst_in;
  ctx.r4.u64 = Ld32(base, obj + 36u) << 2;
  ctx.r5.u64 = 0;
  C::sub_832BB590(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_82551088

namespace n_82AF69B0 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 16528u, sp)) return true;
  const uint32_t r31 = ctx.r3.u32;
  const uint32_t r30 = ctx.r4.u32;
  const uint32_t r28 = ctx.r5.u32;
  const uint32_t r27 = ctx.r6.u32;
  const uint32_t r29 = ctx.r7.u32;
  const uint32_t cached = Ld32(base, r31 + 616u);
  if (cached == 0u) {
    const int64_t flag = static_cast<int8_t>(Ld8(base, r31 + 913u));
    const uint32_t buf = ctx.r1.u32 + 80u;
    ctx.r3.u64 = buf;
    ctx.r4.u64 = Ld32(base, r31 + 540u);
    ctx.r5.s64 = flag;
    C::sub_82479438(ctx, base, s);
    if (s.Stopped()) return true;
    ctx.r3.u64 = r31;
    ctx.r4.u64 = buf;
    ctx.r5.s64 = static_cast<int8_t>(Ld8(base, r31 + 913u));
    ctx.r6.u64 = r28;
    ctx.r7.u64 = r27;
    C::sub_82AC2F90(ctx, base, s);
    if (s.Stopped()) return true;
    ctx.r3.u64 = buf;
    ctx.r4.u64 = Ld32(base, r31 + 640u);
    ctx.r5.u64 = Ld32(base, r31 + 536u);
    C::sub_82A96E80(ctx, base, s);
    if (s.Stopped()) return true;
    ctx.r3.u64 = r30;
    ctx.r4.u64 = buf;
    ctx.r5.u64 = Ld32(base, r31 + 640u);
    ctx.r6.u64 = r29;
    C::sub_82ADB438(ctx, base, s);
    if (s.Stopped()) return true;
  } else {
    ctx.r3.u64 = cached;
    ctx.r4.u64 = Ld32(base, r31 + 640u);
    ctx.r5.u64 = Ld32(base, r31 + 536u);
    C::sub_82A96E80(ctx, base, s);
    if (s.Stopped()) return true;
    ctx.r3.u64 = r30;
    ctx.r4.u64 = Ld32(base, r31 + 616u);
    ctx.r5.u64 = Ld32(base, r31 + 640u);
    ctx.r6.u64 = r29;
    C::sub_82ADB438(ctx, base, s);
    if (s.Stopped()) return true;
    if (!St32(base, s, r31 + 616u, 0u)) return true;
  }
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_82AF69B0

namespace n_83166148 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 192u, sp)) return true;
  const uint32_t r25 = ctx.r3.u32;
  const uint32_t r23 = ctx.r5.u32;
  const uint32_t r26 = r23 >> 3;
  const uint32_t r22 = ctx.r6.u32;
  const uint32_t local = ctx.r1.u32 + 80u;
  ctx.r3.u64 = local;
  ctx.r5.u64 = r26;
  C::sub_830DFC10(ctx, base, s);
  if (s.Stopped()) return true;
  if (Ld8(base, ctx.r1.u32 + 88u) != 0u) {
    const uint32_t r31 = r25 + 8u;
    const uint32_t r24 = Ld32(base, ctx.r1.u32 + 84u);
    const uint32_t r27 = r24 + 16u;
    const uint32_t r28 = Ld8(base, Ld32(base, r25 + 16u) + 11u);
    ctx.r3.u64 = r31;
    if (r28 <= 15u) C::sub_83103EE0(ctx, base, s); else C::sub_83104080(ctx, base, s);
    if (s.Stopped()) return true;
    const uint32_t r29 = ctx.r3.u32;
    uint32_t r30 = 0;
    if (r26 != 0u) {
      ctx.r3.u64 = r31;
      if (r28 <= 15u) C::sub_83103E50(ctx, base, s); else C::sub_83103F98(ctx, base, s);
      if (s.Stopped()) return true;
      r30 = r29 * r26 - ctx.r3.u32;
    }
    ctx.r3.u64 = r31;
    ctx.r4.u64 = r29;
    ctx.r5.u64 = r30;
    ctx.r6.u64 = r27;
    if (r28 <= 15u) C::sub_83113F10(ctx, base, s); else C::sub_83113FF8(ctx, base, s);
    if (s.Stopped()) return true;
    if (!St32(base, s, r24 + 4u, ctx.r3.u32)) return true;
    ctx.r3.u64 = local;
    C::sub_830D6C28(ctx, base, s);
    if (s.Stopped()) return true;
  }
  ctx.r3.u64 = r25 + 8u;
  ctx.r4.u64 = Ld32(base, ctx.r1.u32 + 84u) + 16u;
  ctx.r5.u64 = r23;
  ctx.r6.u64 = r22;
  C::sub_83114110(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_83166148

namespace n_83959A48 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 144u, sp)) return true;
  const uint32_t self = ctx.r3.u32;
  const uint32_t base_ptr = Ld32(base, Ld32(base, self + 8u));
  const uint32_t off = Ld32(base, self + 32u);
  const uint32_t rec = base_ptr + off;
  const uint32_t arg_r26 = Ld32(base, rec);
  const uint32_t r29_ptr = rec + 8u;
  const uint32_t tag = Ld32(base, rec + 8u);
  uint32_t val_ptr = 0;
  if ((tag & 0x7FFFu) != 32767u) {
    ctx.r3.u64 = self + 24u;
    ctx.r4.u64 = tag;
    C::sub_830D2C78(ctx, base, s);
    if (s.Stopped()) return true;
    val_ptr = ctx.r3.u32;
  }
  if (val_ptr == 0u) val_ptr = r29_ptr + 4u;
  const uint32_t r29 = Ld32(base, val_ptr);
  const uint32_t r28 = Ld32(base, rec + 16u);
  const uint32_t r27 = Ld32(base, rec + 20u);
  if (r29 != 0u) {
    const uint32_t obj = Ld32(base, self + 16u);
    const uint32_t idx = Ld32(base, self + 20u);
    ctx.r3.u64 = obj;
    ctx.r4.u64 = idx;
    C::sub_830EA918(ctx, base, s);
    if (s.Stopped()) return true;
    ctx.r4.u64 = arg_r26;
    ctx.r5.u64 = r29;
    ctx.r6.u64 = r27;
    ctx.r7.u64 = r28;
    C::sub_83947C40(ctx, base, s);
    if (s.Stopped()) return true;
    if (!St32(base, s, obj + (idx << 3) + 44u, 0u)) return true;
  }
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_83959A48
