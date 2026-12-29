// banjo-nx - hand-written native versions of hot guest functions (CPU enhancements banjo_hand_*).
//
// The localized copies of tools/localize_native.py keep a function's own statements; these replace the statements:
// the XDK C runtime's memcpy and memset and Direct3D's two shader float-constant writers, written from what the
// routines do. They are sa2-nx's natives (app/src/cpu/hot/n_827F05C0.h, n_827EFEA0.h, n_d3d_constants.h, GPL-3.0;
// the memcpy came there from masseffect-nx's n_82AC4AF0.h): tools/crt_signatures.py of sa2-nx finds the same three C
// runtime routines in Banjo's image (unique matches), and the two constant writers are the same instructions with
// the same two offsets. Banjo's own additions are the two writers of Direct3D's state flush (namespace flush below).
// What is different here is how they are used and checked:
//
//   * Each is a template on the store policy of banjo_hot_common.h, so the guard's logged form records what it is
//     about to write like any generated copy (no hand-written list of written ranges).
//   * tools/localize_native.py puts them IN FRONT of the generated copy of the same function wherever that copy is
//     used: as a hook of its own, and inside every other function's copy that contains it (app/src/cpu/hot/hand.txt).
//     Inside a caller's copy the call is inlined: no hook, no hand-over of every register (on the Switch that
//     hand-over is what made copies with real calls slower than their originals).
//   * A native returns false to DECLINE a call it does not cover (nothing written yet): the generated copy of the
//     original then runs, in the same place.
//   * The registers the original leaves behind as scratch (hand.txt gives them per function; tools/localize_native.py
//     takes them from the original's own statements) are NOT reproduced: the natives write no register. Those
//     registers are left out of the guard's register compare for every hook whose copy contains the native. Sound
//     because they are caller-saved scratch of assembly routines and of a callee the callers reach through the
//     normal calling convention: a caller that read one after the call would get a different value, would act on
//     it, and the guard would see that in everything else it compares.
//
// ARM (the A57 is where this has to pay, and sa2-nx's first native Direct3D layer lost there for reasons no PC run
// showed: docs/api-renderer.md of sa2-nx, section 6): nothing here is per thread (no thread_local: a function call on
// the Switch), nothing copies a context, no loop keeps a count where a store could alias it, nothing is byte-swapped
// word by word (the copies are guest order to guest order), and sizes up to 128 bytes (memcpy; 64 for memset) are
// moved with overlapping 16/8/4/2-byte loads and stores without a call into the C library. In a PC run of title,
// menus, intro and gameplay 62 % of the 21.9 million memcpy calls were under 64 bytes and 21 % were 64 to 127; 46 %
// of the memsets were 4 to 7 bytes; 98 % of the 26 million constant uploads were 1 to 7 vectors.
//
// Guest function addresses may be named in this folder only (tools/direct_calls.py and tools/localize_native.py
// read every other source's addresses as hooked functions; these four are hooked, by app/src/cpu/hot/localized.txt).
#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>

#include <rex/ppc/context.h>

#if defined(__aarch64__)
#include <arm_neon.h>
#endif

#include "cpu/banjo_hot_common.h"
// blur-nx (2026-11-12; port 96): the natives' fmadds / fnmsubs take the generated code's form (tools/fma_single.py
// writes it into the pch; a file without the pch gets the same definition here).
#ifndef REX_FMADDS
#include <rex/ppc/fma_single.h>
#define REX_FMADDS(a, b, c) rex::ppc::FmaddsSingle((a), (b), (c))
#endif
#include <rex/ppc/diet_ops.h>  // katamari-nx: rex::ppc::SingleToDoublePure

// katamari-nx: the in-run A/B's target in its off half (renut_engine/gpu/banjo_renut_tuning.cpp).
#if defined(SSASR_NO_AB)
#include "renut_engine/gpu/ssasr_no_ab.h"
#else
#include <atomic>
#include <rex/latched_switch.h>  // port 459
// Port 1291, idea 3500 (2026-12-27): quiet copy/fill routines.
#if defined(__SWITCH__) && defined(__aarch64__) && !defined(RENUT_NATIVES_LIBC_COPIES)
[[gnu::always_inline]] inline void RexCopyUp(uint8_t* d, const uint8_t* s, uint64_t n) {
  register uint8_t* rd_ __asm__("x0") = d;
  register const uint8_t* rs_ __asm__("x1") = s;
  register uint64_t rn_ __asm__("x2") = n;
  __asm__ __volatile__("bl RexQuietCopy" : "+r"(rd_), "+r"(rs_), "+r"(rn_), "+m"(*(uint8_t(*)[])d) : "m"(*(const uint8_t(*)[])s) : "x16", "x30", "v30", "v31", "cc");
}
[[gnu::always_inline]] inline void RexFillUp(uint8_t* d, uint8_t v, uint64_t n) {
  register uint8_t* rd_ __asm__("x0") = d;
  register uint32_t rv_ __asm__("w1") = v;
  register uint64_t rn_ __asm__("x2") = n;
  __asm__ __volatile__("bl RexQuietFill" : "+r"(rd_), "+r"(rn_), "+m"(*(uint8_t(*)[])d) : "r"(rv_) : "x16", "x30", "v30", "cc");
}
#else
[[gnu::always_inline]] inline void RexCopyUp(uint8_t* d, const uint8_t* s, uint64_t n) { std::memmove(d, s, n); }
[[gnu::always_inline]] inline void RexFillUp(uint8_t* d, uint8_t v, uint64_t n) { std::memset(d, v, n); }
#endif
namespace banjo::renut_gpu {
extern std::atomic<int> g_ab_off;
extern int g_ab_off_plain;  // the same, a plain int (the T4 form's choice, A/B 662)
}  // namespace banjo::renut_gpu
#endif

// Port 1857: a native's own places for the game's `native` rules (tools/prefetch_ahead.py).
#if !defined(REX_PF_NATIVE)
#define REX_PF_NATIVE(function, place, p, ...) ((void)(p))
#endif

namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
// katamari-nx: kMatCopy / kMatMul / kMatTranslation are Beautiful Katamari's (the end of this file); kMemset serves its
// C runtime memset too. N&B's other natives stay for reference: hand.txt does not list them here, so they never compile.
enum : uint32_t {
  kMemcpy = 0,
  kMemset = 1,
  kConstants = 2,
  kFlush = 3,
  kAudioFilter = 4,
  kXAudioMix = 5,
  kMatCopy = 6,
  kMatMul = 7,
  kMatTranslation = 8,
  kMatIdentity = 9,
  kMatCompare = 10,
  kCopyWords = 11,
  kStringHash = 12,
  kVec4Update = 13,
  kMatProduct = 14,
  kVecSet = 15,
  kSphereBox = 16,
  kRotate = 17,
  kTransform = 18,
  kIntegrate = 19,
  kSine = 20,
  kXformChain = 21,  // katamari-nx (2026-11-01, rc10): sub_82277E70
  kBoxTest = 22,     // sub_82265C08
  kXlateMul = 23,    // sub_8223A970
  kViewConstants = 24,  // ncaa: sub_82467FD8
  kSlotFlush = 25,      // ncaa: sub_82469110
  // ncaa (2026-12-20): app/src/cpu/hot/ncaa_hand_anim.h
  kNcaaPose = 26,          // sub_82A8BE70
  kNcaaBoneLocal = 27,     // sub_82A84050
  kNcaaConstraint = 28,    // sub_8248C830
  kNcaaPaletteRemap = 29,  // sub_82A96E80
  kNcaaPalette = 30,       // sub_8245B8B0
  kNcaaRecordInit = 31,    // sub_82DD69F0
  kNcaaRecordCopy = 32,    // sub_82DE5CC8
  kBaseNatives = 33,
  kNatives = 33
};
inline constexpr uint32_t kOwnAddresses[1] = {0};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

namespace detail {

// 16 bytes through a register (any alignment). Two forms (the redesign table's T4, 2026-12-17/18): B16T<false>, an inline memcpy,
// which GCC's Cortex-A57 tuning moves through two general registers each; B16T<true>, a NEON q register (vld1q_u8 / vst1q_u8; a
// small compile of CopySmall + CopyMedium: 59 -> 43 instructions, 4 -> 0 stack accesses). The same bytes in the same order. Which
// one the natives use: WithB16 below (the memcpy form unless the build says otherwise; in-run A/B 662 with RENUT_HAND_B16_AB).
#if defined(__aarch64__) && !defined(RENUT_HAND_B16_MEMCPY)
#define RENUT_HAND_B16_HAS_NEON 1
#else
#define RENUT_HAND_B16_HAS_NEON 0
#endif
template <bool Neon>
struct B16T {
  uint8_t b[16];
};
template <bool Neon>
[[gnu::always_inline]] inline B16T<Neon> L16(const uint8_t* p) {
  B16T<Neon> v;
  std::memcpy(v.b, p, 16);
  return v;
}
template <bool Neon>
[[gnu::always_inline]] inline void S16(uint8_t* p, const B16T<Neon>& v) { std::memcpy(p, v.b, 16); }
template <bool Neon>
[[gnu::always_inline]] inline B16T<Neon> Splat16(uint8_t x) {
  B16T<Neon> v;
  std::memset(v.b, x, 16);
  return v;
}
#if RENUT_HAND_B16_HAS_NEON
template <>
struct B16T<true> {
  uint8x16_t v;
};
template <>
[[gnu::always_inline]] inline B16T<true> L16<true>(const uint8_t* p) { return B16T<true>{vld1q_u8(p)}; }
template <>
[[gnu::always_inline]] inline void S16<true>(uint8_t* p, const B16T<true>& v) { vst1q_u8(p, v.v); }
template <>
[[gnu::always_inline]] inline B16T<true> Splat16<true>(uint8_t x) { return B16T<true>{vdupq_n_u8(x)}; }
#endif
// The form a native's copy takes: f(std::true_type{}) for the NEON one, f(std::false_type{}) for the memcpy one. CMake
// RENUT_HAND_B16_NEON: the NEON form; RENUT_HAND_B16_AB (a measurement build): the NEON form except in the off half of the in-run
// A/B's target 662, chosen once a call.
constexpr int kB16AbTarget = 662;
template <class F>
[[gnu::always_inline]] inline void WithB16(F&& f) {
#if RENUT_HAND_B16_HAS_NEON && defined(RENUT_HAND_B16_AB) && !defined(SSASR_NO_AB)
  if (::banjo::renut_gpu::g_ab_off_plain != kB16AbTarget) f(std::true_type{});
  else f(std::false_type{});
#elif RENUT_HAND_B16_HAS_NEON && defined(RENUT_HAND_B16_NEON)
  f(std::true_type{});
#else
  f(std::false_type{});
#endif
}

// 1 <= n <= 64; all loads before all stores (memmove semantics for dst <= src overlap).
template <bool N = false>
[[gnu::always_inline]] inline void CopySmall(uint8_t* d, const uint8_t* s, uint32_t n) {
  if (n >= 16) {
    if (n > 32) {
      const B16T<N> a = L16<N>(s), b = L16<N>(s + 16), c = L16<N>(s + n - 32), e = L16<N>(s + n - 16);
      S16<N>(d, a);
      S16<N>(d + 16, b);
      S16<N>(d + n - 32, c);
      S16<N>(d + n - 16, e);
    } else {
      const B16T<N> a = L16<N>(s), e = L16<N>(s + n - 16);
      S16<N>(d, a);
      S16<N>(d + n - 16, e);
    }
  } else if (n >= 8) {
    uint64_t a, e;
    std::memcpy(&a, s, 8);
    std::memcpy(&e, s + n - 8, 8);
    std::memcpy(d, &a, 8);
    std::memcpy(d + n - 8, &e, 8);
  } else if (n >= 4) {
    uint32_t a, e;
    std::memcpy(&a, s, 4);
    std::memcpy(&e, s + n - 4, 4);
    std::memcpy(d, &a, 4);
    std::memcpy(d + n - 4, &e, 4);
  } else if (n >= 2) {
    uint16_t a, e;
    std::memcpy(&a, s, 2);
    std::memcpy(&e, s + n - 2, 2);
    std::memcpy(d, &a, 2);
    std::memcpy(d + n - 2, &e, 2);
  } else {
    *d = *s;
  }
}

// 64 < n <= 128; all loads before all stores. (Banjo's calls: a fifth are 64 to 127 bytes.)
template <bool N = false>
[[gnu::always_inline]] inline void CopyMedium(uint8_t* d, const uint8_t* s, uint32_t n) {
  const B16T<N> a = L16<N>(s), b = L16<N>(s + 16), c = L16<N>(s + 32), e = L16<N>(s + 48);
  const B16T<N> f = L16<N>(s + n - 64), g = L16<N>(s + n - 48), h = L16<N>(s + n - 32), i = L16<N>(s + n - 16);
  S16<N>(d, a);
  S16<N>(d + 16, b);
  S16<N>(d + 32, c);
  S16<N>(d + 48, e);
  S16<N>(d + n - 64, f);
  S16<N>(d + n - 48, g);
  S16<N>(d + n - 32, h);
  S16<N>(d + n - 16, i);
}

// 1 <= n <= 64, every byte = v.
template <bool N = false>
[[gnu::always_inline]] inline void FillSmall(uint8_t* d, uint8_t v, uint32_t n) {
  if (n >= 16) {
    const B16T<N> x = Splat16<N>(v);
    S16<N>(d, x);
    S16<N>(d + n - 16, x);
    if (n > 32) {
      S16<N>(d + 16, x);
      S16<N>(d + n - 32, x);
    }
  } else {
    const uint64_t x = uint64_t(v) * 0x0101010101010101ull;
    if (n >= 8) {
      std::memcpy(d, &x, 8);
      std::memcpy(d + n - 8, &x, 8);
    } else if (n >= 4) {
      std::memcpy(d, &x, 4);
      std::memcpy(d + n - 4, &x, 4);
    } else if (n >= 2) {
      std::memcpy(d, &x, 2);
      std::memcpy(d + n - 2, &x, 2);
    } else {
      *d = v;
    }
  }
}

// [a, a + n) is one stretch of host memory: it does not wrap around 4 GB and (on hosts with the physical-view
// offset) does not cross its boundary. n >= 1.
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}

// sasrt-nx (2026-11-11, port 74; its idea 57, sasrt-nx's of 2026-11-08): the four stvewx of one vector at e0, e0 + 4,
// e0 + 8, e0 + 12 (e0 4-aligned), merged by tools/localize_native.py (merge_vector_stores): word j of [e0, e0 + 16) gets
// the vector's lane 3 - (((e0 >> 2) + j) & 3) (the generated code's lane-by-address form); with the host's lane order
// that is the vector rotated by (e0 >> 2) & 3 lanes, then one byte-swapped 16-byte store, and the four card marks of
// the four stores (REX_CARD as this header is read: before banjo_hot_prelude.h's card runs, so they mark at once).
// false: the logged form's run is over (nothing written).
template <class S>
[[gnu::always_inline]] inline bool StoreWordsOfVector(uint8_t* base, S& s, uint32_t e0, const PPCVRegister& v) {
  if (!s.Note(e0, 16u)) return false;
  simde__m128i h = simde_mm_load_si128((const simde__m128i*)v.u8);
  switch ((e0 >> 2) & 3u) {
    case 1:
      h = simde_mm_shuffle_epi32(h, 0x93);  // lanes (3, 0, 1, 2)
      break;
    case 2:
      h = simde_mm_shuffle_epi32(h, 0x4E);  // lanes (2, 3, 0, 1)
      break;
    case 3:
      h = simde_mm_shuffle_epi32(h, 0x39);  // lanes (1, 2, 3, 0)
      break;
    default:
      break;
  }
  simde_mm_storeu_si128((simde__m128i*)REX_RAW_ADDR(e0), REX_BSWAP128(h));
  REX_CARD(e0);
  REX_CARD(e0 + 4u);
  REX_CARD(e0 + 8u);
  REX_CARD(e0 + 12u);
  return true;
}

// sub_82467DB8 (the XDK's 4x4 inverse, by cofactors and one Newton step on the reciprocal determinant) on the four rows
// as they sit in host registers: its own statements with the stack round trips taken out. The determinant, which
// sub_82A81F70 only stores in its own frame, is not stored.
[[gnu::noinline]] inline void Inverse4x4(PPCContext& __restrict ctx, const PPCVRegister* __restrict in, PPCVRegister* __restrict out) {
  PPCVRegister v0{}, v1{}, v2{}, v3{}, v4{}, v5{}, v6{}, v7{}, v8{}, v9{}, v10{}, v11{}, v12{}, v13{}, v30{}, v31{}, v32{}, v33{}, v34{}, v35{}, v36{}, v37{}, v38{}, v39{}, v40{}, v41{}, v42{}, v43{}, v44{}, v45{}, v46{}, v47{}, v48{}, v49{}, v50{}, v51{}, v52{}, v53{}, v54{}, v55{}, v56{}, v57{}, v58{}, v59{}, v60{}, v61{}, v62{}, v63{};
  PPCVRegister vTemp{};
  PPCRegister temp{};
  ctx.fpscr.enableFlushMode();
  simde_mm_store_si128((simde__m128i*)v63.u32, simde_mm_set1_epi32(int(0xFFFFFFFF)));
  {
  simde__m128i a = simde_mm_load_si128((simde__m128i*)v63.u8);
  simde__m128i b = simde_mm_load_si128((simde__m128i*)v63.u8);
  simde__m128i shift = simde_mm_and_si128(b, simde_mm_set1_epi32(0x1F));
  simde_mm_store_si128((simde__m128i*)v59.u8, REX_SLLV_31(a, shift));
  }
  v63 = in[1];
  v62 = in[3];
  v60 = in[2];
  v61 = in[0];
  simde_mm_store_si128((simde__m128i*)v56.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)v60.u32), simde_mm_load_si128((simde__m128i*)v61.u32)));
  simde_mm_store_si128((simde__m128i*)v58.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)v62.u32), simde_mm_load_si128((simde__m128i*)v63.u32)));
  simde_mm_store_si128((simde__m128i*)v52.u8, simde_mm_load_si128((simde__m128i*)v56.u8));
  simde_mm_store_si128((simde__m128i*)v57.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)v62.u32), simde_mm_load_si128((simde__m128i*)v63.u32)));
  simde_mm_store_si128((simde__m128i*)v55.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)v60.u32), simde_mm_load_si128((simde__m128i*)v61.u32)));
  simde_mm_store_si128((simde__m128i*)v63.u32, simde_mm_set1_epi32(int(0x0)));
  simde_mm_store_si128((simde__m128i*)v53.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)v58.u32), simde_mm_load_si128((simde__m128i*)v56.u32)));
  simde_mm_store_si128((simde__m128i*)v0.u8, simde_mm_load_si128((simde__m128i*)v58.u8));
  simde_mm_store_si128((simde__m128i*)v51.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)v58.u32), simde_mm_load_si128((simde__m128i*)v56.u32)));
  simde_mm_store_si128((simde__m128i*)v54.u8, simde_mm_load_si128((simde__m128i*)v57.u8));
  simde_mm_store_si128((simde__m128i*)v50.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)v57.u32), simde_mm_load_si128((simde__m128i*)v55.u32)));
  simde_mm_store_ps(v52.f32, simde_mm_blend_ps(simde_mm_load_ps(v52.f32), simde_mm_permute_ps(simde_mm_load_ps(v55.f32), 78), 3));
  simde_mm_store_si128((simde__m128i*)v49.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)v57.u32), simde_mm_load_si128((simde__m128i*)v55.u32)));
  simde_mm_store_si128((simde__m128i*)v13.u8, simde_mm_load_si128((simde__m128i*)v55.u8));
  simde_mm_store_si128((simde__m128i*)v48.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v53.u32), 0xFA));
  simde_mm_store_ps(v0.f32, simde_mm_blend_ps(simde_mm_load_ps(v0.f32), simde_mm_permute_ps(simde_mm_load_ps(v57.f32), 78), 3));
  simde_mm_store_si128((simde__m128i*)v47.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v51.u32), 0x44));
  simde_mm_store_ps(v54.f32, simde_mm_blend_ps(simde_mm_load_ps(v54.f32), simde_mm_permute_ps(simde_mm_load_ps(v58.f32), 78), 12));
  simde_mm_store_si128((simde__m128i*)v12.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v53.u32), 0x44));
  simde_mm_store_si128((simde__m128i*)v11.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v51.u32), 0xFA));
  simde_mm_store_ps(v13.f32, simde_mm_blend_ps(simde_mm_load_ps(v13.f32), simde_mm_permute_ps(simde_mm_load_ps(v56.f32), 78), 12));
  simde_mm_store_si128((simde__m128i*)v46.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v50.u32), 0x44));
  ctx.fpscr.enableFlushMode();
  simde_mm_store_ps(v5.f32, simde_mm_mul_ps(simde_mm_load_ps(v48.f32), simde_mm_load_ps(v47.f32)));
  simde_mm_store_si128((simde__m128i*)v45.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v49.u32), 0xFA));
  simde_mm_store_ps(v6.f32, simde_mm_mul_ps(simde_mm_load_ps(v52.f32), simde_mm_load_ps(v54.f32)));
  simde_mm_store_si128((simde__m128i*)v10.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v49.u32), 0x44));
  simde_mm_store_si128((simde__m128i*)v9.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v50.u32), 0xFA));
  simde_mm_store_si128((simde__m128i*)v42.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v50.u32), 0x9E));
  simde_mm_store_ps(v4.f32, simde_mm_mul_ps(simde_mm_load_ps(v45.f32), simde_mm_load_ps(v46.f32)));
  simde_mm_store_si128((simde__m128i*)v44.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v51.u32), 0x9E));
  simde_mm_store_si128((simde__m128i*)v43.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v53.u32), 0x7B));
  simde_mm_store_si128((simde__m128i*)v41.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v49.u32), 0x7B));
  simde_mm_store_si128((simde__m128i*)v8.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v50.u32), 0x49));
  simde_mm_store_si128((simde__m128i*)v40.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)v59.u32), simde_mm_load_si128((simde__m128i*)v63.u32)));
  simde_mm_store_si128((simde__m128i*)v39.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)v63.u32), simde_mm_load_si128((simde__m128i*)v59.u32)));
  simde_mm_store_si128((simde__m128i*)v7.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v49.u32), 0x12));
  simde_mm_store_si128((simde__m128i*)v38.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v50.u32), 0x33));
  simde_mm_store_ps(v3.f32, REX_VNMSUBFP(simde_mm_load_ps(v12.f32), simde_mm_load_ps(v11.f32), simde_mm_load_ps(v5.f32)));
  simde_mm_store_si128((simde__m128i*)v5.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v51.u32), 0x49));
  simde_mm_store_ps(v12.f32, REX_VNMSUBFP(simde_mm_load_ps(v0.f32), simde_mm_load_ps(v13.f32), simde_mm_load_ps(v6.f32)));
  simde_mm_store_si128((simde__m128i*)v6.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v53.u32), 0x12));
  simde_mm_store_ps(v0.f32, REX_VNMSUBFP(simde_mm_load_ps(v10.f32), simde_mm_load_ps(v9.f32), simde_mm_load_ps(v4.f32)));
  simde_mm_store_si128((simde__m128i*)v37.u8, simde_mm_load_si128((simde__m128i*)v3.u8));
  simde_mm_store_si128((simde__m128i*)v36.u8, simde_mm_load_si128((simde__m128i*)v12.u8));
  simde_mm_store_si128((simde__m128i*)v13.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v37.u32), 0x63));
  simde_mm_store_si128((simde__m128i*)v35.u8, simde_mm_load_si128((simde__m128i*)v0.u8));
  simde_mm_store_si128((simde__m128i*)v0.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v37.u32), 0x39));
  simde_mm_store_si128((simde__m128i*)v34.u8, simde_mm_load_si128((simde__m128i*)v13.u8));
  simde_mm_store_si128((simde__m128i*)v12.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v35.u32), 0x63));
  simde_mm_store_si128((simde__m128i*)v11.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v35.u32), 0x39));
  simde_mm_store_si128((simde__m128i*)v33.u8, simde_mm_load_si128((simde__m128i*)v0.u8));
  simde_mm_store_ps(v0.f32, simde_mm_blend_ps(simde_mm_load_ps(v0.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 147), 1));
  simde_mm_store_ps(v13.f32, simde_mm_blend_ps(simde_mm_load_ps(v13.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 78), 2));
  simde_mm_store_ps(v34.f32, simde_mm_blend_ps(simde_mm_load_ps(v34.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 147), 8));
  simde_mm_store_si128((simde__m128i*)v32.u8, simde_mm_load_si128((simde__m128i*)v12.u8));
  simde_mm_store_si128((simde__m128i*)v62.u8, simde_mm_load_si128((simde__m128i*)v11.u8));
  simde_mm_store_ps(v33.f32, simde_mm_blend_ps(simde_mm_load_ps(v33.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 228), 4));
  simde_mm_store_ps(v4.f32, simde_mm_mul_ps(simde_mm_load_ps(v42.f32), simde_mm_load_ps(v34.f32)));
  simde_mm_store_ps(v32.f32, simde_mm_blend_ps(simde_mm_load_ps(v32.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 57), 8));
  simde_mm_store_ps(v62.f32, simde_mm_blend_ps(simde_mm_load_ps(v62.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 78), 4));
  simde_mm_store_ps(v3.f32, simde_mm_mul_ps(simde_mm_load_ps(v41.f32), simde_mm_load_ps(v33.f32)));
  simde_mm_store_ps(v2.f32, simde_mm_mul_ps(simde_mm_load_ps(v44.f32), simde_mm_load_ps(v32.f32)));
  simde_mm_store_ps(v1.f32, simde_mm_mul_ps(simde_mm_load_ps(v43.f32), simde_mm_load_ps(v62.f32)));
  simde_mm_store_ps(v30.f32, REX_VNMSUBFP(simde_mm_load_ps(v8.f32), simde_mm_load_ps(v0.f32), simde_mm_load_ps(v4.f32)));
  simde_mm_store_si128((simde__m128i*)v61.u8, simde_mm_alignr_epi8(simde_mm_load_si128((simde__m128i*)v37.u8), simde_mm_load_si128((simde__m128i*)v36.u8), 8));
  simde_mm_store_ps(v12.f32, simde_mm_blend_ps(simde_mm_load_ps(v12.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 228), 2));
  simde_mm_store_ps(v11.f32, simde_mm_blend_ps(simde_mm_load_ps(v11.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 57), 1));
  simde_mm_store_ps(v3.f32, REX_VNMSUBFP(simde_mm_load_ps(v7.f32), simde_mm_load_ps(v13.f32), simde_mm_load_ps(v3.f32)));
  simde_mm_store_si128((simde__m128i*)v4.u8, simde_mm_xor_si128(simde_mm_load_si128((simde__m128i*)v38.u8), simde_mm_load_si128((simde__m128i*)v40.u8)));
  simde_mm_store_si128((simde__m128i*)v10.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v37.u32), 0xB1));
  simde_mm_store_si128((simde__m128i*)v9.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v35.u32), 0xB1));
  simde_mm_store_si128((simde__m128i*)v31.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v61.u32), 0xC7));
  simde_mm_store_ps(v7.f32, REX_VNMSUBFP(simde_mm_load_ps(v6.f32), simde_mm_load_ps(v12.f32), simde_mm_load_ps(v1.f32)));
  simde_mm_store_ps(v6.f32, REX_VNMSUBFP(simde_mm_load_ps(v5.f32), simde_mm_load_ps(v11.f32), simde_mm_load_ps(v2.f32)));
  simde_mm_store_si128((simde__m128i*)v60.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v49.u32), 0x8D));
  simde_mm_store_si128((simde__m128i*)v59.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v51.u32), 0x33));
  simde_mm_store_ps(v10.f32, simde_mm_blend_ps(simde_mm_load_ps(v10.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 147), 9));
  simde_mm_store_si128((simde__m128i*)v58.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v53.u32), 0x8D));
  simde_mm_store_ps(v9.f32, simde_mm_blend_ps(simde_mm_load_ps(v9.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 57), 9));
  simde_mm_store_ps(v13.f32, REX_VMADDFP(simde_mm_load_ps(v4.f32), simde_mm_load_ps(v31.f32), simde_mm_load_ps(v30.f32)));
  simde_mm_store_si128((simde__m128i*)v57.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)v36.u32), simde_mm_load_si128((simde__m128i*)v35.u32)));
  simde_mm_store_si128((simde__m128i*)v0.u8, simde_mm_xor_si128(simde_mm_load_si128((simde__m128i*)v60.u8), simde_mm_load_si128((simde__m128i*)v39.u8)));
  simde_mm_store_si128((simde__m128i*)v8.u8, simde_mm_xor_si128(simde_mm_load_si128((simde__m128i*)v59.u8), simde_mm_load_si128((simde__m128i*)v40.u8)));
  simde_mm_store_si128((simde__m128i*)v12.u8, simde_mm_xor_si128(simde_mm_load_si128((simde__m128i*)v58.u8), simde_mm_load_si128((simde__m128i*)v39.u8)));
  simde_mm_store_si128((simde__m128i*)v11.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v57.u32), 0xCB));
  simde_mm_store_ps(v5.f32, REX_VMADDFP(simde_mm_load_ps(v0.f32), simde_mm_load_ps(v10.f32), simde_mm_load_ps(v3.f32)));
  simde_mm_store_ps(v9.f32, REX_VMADDFP(simde_mm_load_ps(v12.f32), simde_mm_load_ps(v9.f32), simde_mm_load_ps(v7.f32)));
  simde_mm_store_ps(v8.f32, REX_VMADDFP(simde_mm_load_ps(v8.f32), simde_mm_load_ps(v11.f32), simde_mm_load_ps(v6.f32)));
  simde_mm_store_ps(v62.f32, simde_mm_dp_ps(simde_mm_load_ps(v13.f32), simde_mm_load_ps(v49.f32), 0xFF));
  REX_FLUSH_KNOWN_ON();
  simde_mm_store_ps(v0.f32, REX_VREFP(simde_mm_load_ps(v62.f32)));
  REX_VUPKD3D_SHORT2(vTemp, temp, v63);
  v56 = vTemp;
  simde_mm_store_si128((simde__m128i*)v12.u8, simde_mm_load_si128((simde__m128i*)v62.u8));
  simde_mm_store_si128((simde__m128i*)v7.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v56.u32), 0x0));
  simde_mm_store_si128((simde__m128i*)v11.u8, simde_mm_load_si128((simde__m128i*)v7.u8));
  simde_mm_store_ps(v6.f32, REX_VNMSUBFP(simde_mm_load_ps(v12.f32), simde_mm_load_ps(v0.f32), simde_mm_load_ps(v7.f32)));
  simde_mm_store_si128((simde__m128i*)v10.u8, simde_mm_load_si128((simde__m128i*)v0.u8));
  simde_mm_store_ps(v0.f32, REX_VMADDFP(simde_mm_load_ps(v0.f32), simde_mm_load_ps(v6.f32), simde_mm_load_ps(v0.f32)));
  simde_mm_store_si128((simde__m128i*)v12.u8, simde_mm_load_si128((simde__m128i*)v0.u8));
  simde_mm_store_ps(v6.f32, simde_mm_cmpeq_ps(simde_mm_load_ps(v0.f32), simde_mm_load_ps(v0.f32)));
  simde_mm_store_ps(v11.f32, REX_VNMSUBFP(simde_mm_load_ps(v62.f32), simde_mm_load_ps(v12.f32), simde_mm_load_ps(v11.f32)));
  simde_mm_store_ps(v0.f32, REX_VMADDFP(simde_mm_load_ps(v0.f32), simde_mm_load_ps(v11.f32), simde_mm_load_ps(v0.f32)));
  simde_mm_store_si128((simde__m128i*)v12.u8, REX_VSEL(simde_mm_load_si128((simde__m128i*)v6.u8), simde_mm_load_si128((simde__m128i*)v10.u8), simde_mm_load_si128((simde__m128i*)v0.u8)));
  simde_mm_store_ps(v55.f32, simde_mm_mul_ps(simde_mm_load_ps(v13.f32), simde_mm_load_ps(v12.f32)));
  simde_mm_store_ps(v54.f32, simde_mm_mul_ps(simde_mm_load_ps(v5.f32), simde_mm_load_ps(v12.f32)));
  simde_mm_store_ps(v53.f32, simde_mm_mul_ps(simde_mm_load_ps(v8.f32), simde_mm_load_ps(v12.f32)));
  simde_mm_store_ps(v52.f32, simde_mm_mul_ps(simde_mm_load_ps(v9.f32), simde_mm_load_ps(v12.f32)));
  out[0] = v55;
  out[1] = v54;
  out[2] = v53;
  out[3] = v52;
}

}  // namespace detail

// sub_82C111C0 - XDK C runtime memcpy: r3 = dst, r4 = src, r5 = n (its 32-bit part); returns r3 as it came.
//
// The original stores r3 at -8(r1) first (a real store: it reloads r3 from there at every return), then copies
// FORWARD: a byte head up to 8-byte dst alignment, then 128-byte blocks / doublewords / words / bytes chosen by the
// alignment of src; dcbt / dcbtst are hints. Facts used:
//   * every size and address is the 32-bit part (cmplw, rlwinm, ea = u32 + u32);
//   * no loop reads past src + n or writes past dst + n;
//   * within each unit all loads precede its stores and units run upward: for dst <= src the result is memmove's,
//     for ranges that do not overlap a plain copy. For dst > src with dst - src < n the forward copy smears bytes it
//     already copied: DECLINED;
//   * n == 0 copies nothing (the save of r3 still happens).
// Also declined: ranges that wrap around 4 GB, and a destination that covers the save slot (the original would then
// return what was copied over it).
// Scratch the original leaves and this does not reproduce (hand.txt): r0, r4-r12.
namespace n_82C111C0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32, slot = ctx.r1.u32 - 8u;
  s.Hand(kMemcpy, n);
  if (n) {
    if (uint32_t(dst - src - 1u) < n - 1u) [[unlikely]] return false;  // dst > src, dst - src < n
    if (!detail::Straight(dst, n) || !detail::Straight(src, n)) [[unlikely]] return false;
    if (uint64_t(uint32_t(slot + 7u - dst)) < uint64_t(n) + 7u) [[unlikely]] return false;  // dst covers the slot
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t saved = __builtin_bswap64(ctx.r3.u64);
  std::memcpy(::banjo::hot::Raw(base, slot), &saved, 8);
  if (n == 0) return true;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  const uint8_t* p = ::banjo::hot::Raw(base, src);
  if (n <= 64) {
    detail::WithB16([&](auto neon) { detail::CopySmall<decltype(neon)::value>(d, p, n); });
  } else if (n <= 128) {
    detail::WithB16([&](auto neon) { detail::CopyMedium<decltype(neon)::value>(d, p, n); });
  } else if (uint32_t(src - dst) < n) {
    std::memmove(d, p, n);  // dst < src (or equal), overlapping: the forward copy is memmove
  } else {
    std::memcpy(d, p, n);
  }
  return true;
}

}  // namespace n_82C111C0

// sub_82C116F0 - XDK C runtime memset: r3 = dst, r4 = value (its low byte), r5 = n; r3 is not written.
//
// The original (ori r6,r3,0; ctr = n + 1): single bytes until r6 is 4-aligned or n is used up, the low byte of r4
// replicated into a word, 16-byte blocks of four stw, up to three stw, up to three stb. Every store writes that byte,
// each byte of [dst, dst + n) exactly once, nothing outside, and nothing is read. Facts used:
//   * ctr = r5 + 1 is 64-bit: with anything in the upper half of r5 the head loop could run past n: DECLINED;
//   * ranges that wrap around 4 GB are declined.
// Scratch not reproduced (hand.txt): r0, r4, r5, r6.
namespace n_82C116F0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemset)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, n = ctx.r5.u32;
  s.Hand(kMemset, n);
  if (n == 0) return true;
  if (!detail::Straight(dst, n)) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (n <= 64) {
    detail::WithB16([&](auto neon) { detail::FillSmall<decltype(neon)::value>(d, ctx.r4.u8, n); });
  } else {
    std::memset(d, int(ctx.r4.u8), n);
  }
  return true;
}

}  // namespace n_82C116F0

// Direct3D's two shader float-constant writers (called for every constant upload of every draw):
//   sub_821FE108: r3 = device, r4 = first constant, r5 = source (any alignment), r6 = count of 16-byte vectors,
//                 r7 = 64-bit dirty bits. Destination ((r3 + (r4 + 120) * 16) & ~15) + 16 k; dirty mask at r3 + 0.
//   sub_821FE230: the same with (r4 + 376) and the dirty mask at r3 + 8.
// The originals copy four vectors per iteration, then one per iteration: lvlx + lvrx + vor is an unaligned 16-byte
// load (lvrx at an aligned address loads nothing), stvx128 an aligned store, dcbt are hints; then ld / or r7 / std on
// the dirty mask. Facts used:
//   * every address is the 32-bit part. The counters here are 32-bit compares (addic. / cmplwi), but r9 = r6 is
//     decremented as 64 bits: a count with anything in its upper half is DECLINED;
//   * the four-at-a-time loop loads its four vectors before it stores them: ranges that overlap are DECLINED, as are
//     ranges that wrap around 4 GB;
//   * the dirty mask is read after the copy, in the same order here;
//   * the base game's originals saved r31 at -8(r1) first (eight zero bytes, the local r31); title update 3's
//     compile of them saves nothing (count loop on ctr, r8 for the third offset), so nothing is written there.
// Scratch not reproduced (hand.txt): r4, r5, r6, r8-r11, v0, v10-v13.
namespace constants {

template <class S>
[[gnu::always_inline]] inline bool Upload(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s,
                                          uint32_t first, uint32_t mask_offset) {
  if (!On(kConstants)) [[unlikely]] return false;
  if (ctx.r6.u64 >> 32) [[unlikely]] return false;
  const uint32_t count = ctx.r6.u32, src = ctx.r5.u32, mask = ctx.r3.u32 + mask_offset;
  const uint32_t dst = (((ctx.r4.u32 + first) << 4) + ctx.r3.u32) & ~15u;
  s.Hand(kConstants, count);
  if (mask > 0xFFFFFFF7u) [[unlikely]] return false;
  if (count > 0x0FFFFFFFu) [[unlikely]] return false;
  const uint32_t bytes = count << 4;
  if (count) {
    if (!detail::Straight(dst, bytes) || !detail::Straight(src, bytes)) [[unlikely]] return false;
    if (uint32_t(src - dst) < bytes || uint32_t(dst - src) < bytes) [[unlikely]] return false;
  }
  // (Title update 3, banjo-nx 2026-10-29: its writers save no register, so the base's eight zero bytes at r1 - 8 are
  // not written; the guard found them as the one difference of the PC run's 64-call checks.)
  if (count) {
    if (!s.Note(dst, bytes)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, bytes);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    const uint8_t* p = ::banjo::hot::Raw(base, src);
    if (count <= 8) {
      const uint8_t* const end = p + bytes;  // (a pointer cursor: no store here can alias the loop's bound)
      do {
        detail::S16<false>(d, detail::L16<false>(p));
        d += 16;
        p += 16;
      } while (p != end);
    } else {
      std::memcpy(d, p, bytes);
    }
  }
  if (!s.Note(mask, 8)) [[unlikely]] return true;
  ::banjo::hot::Card(base, mask, 8);
  uint64_t m;
  std::memcpy(&m, ::banjo::hot::Raw(base, mask), 8);
  m |= __builtin_bswap64(ctx.r7.u64);
  std::memcpy(::banjo::hot::Raw(base, mask), &m, 8);
  return true;
}

}  // namespace constants

namespace n_821FE108 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return constants::Upload(ctx, base, s, 120, 0);
}
}  // namespace n_821FE108

namespace n_821FE230 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return constants::Upload(ctx, base, s, 376, 8);
}
}  // namespace n_821FE230

// Direct3D's state flush, the two functions that turn dirty bits into PM4 packets in the command buffer (called by
// the flush of every draw, once per dirty block of state):
//   sub_821FBC70: r3 = device, r4 = 64 dirty bits (bit 63 first), r5 = register number of the first bit, r6 = the
//                 shadow words (word i belongs to bit i). For every run of set bits: a type-0 header
//                 ((length - 1) << 16 | register) and the run's words, appended after the write pointer at device + 48
//                 (which names the last word written); the new pointer is stored at the end.
//   sub_821FC1C8: the same for the float constants, one bit per block of four vectors (16 registers, 64 bytes): the
//                 run is first padded with type-2 packets (0x80000000) so that its vectors land 16-aligned (the
//                 original stores them with stvx), then header ((16 * blocks - 1) << 16 | register) and the blocks.
// Facts used:
//   * both reload the buffer's limit (device + 52) for every run and call Direct3D's "more space" function when a
//     run does not fit: a call in which a run could fail is DECLINED before anything is written (Runs below);
//   * no dirty bit at all is declined (the originals would then write a run of length 0 and loop);
//   * words go from guest memory to guest memory unchanged: no byte order is touched;
//   * the constants' source must be 16-aligned and the write pointer a multiple of 4 (the vector loads and stores
//     round their addresses down): otherwise declined;
//   * the buffer between the write pointer and its limit must not overlap the shadow words or the device's two
//     pointer words (declined), and no address may be near the top of the 4 GB;
//   * the originals' prologue links a stack frame (stwu r1,-144 / -176): the old stack pointer is stored at the new
//     one unless the build elides the back chain (REX_BACK_CHAIN_ELIDE, off in the shipped build). Their saves of the
//     non-volatile registers are not stores in the generated code (those registers are locals of the function).
// Scratch not reproduced (hand.txt): r4-r12, and v0, v11-v13 for the constants. r1 and r3 end as they came.
namespace flush {

[[gnu::always_inline]] inline uint32_t Load32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void Store32(uint8_t* p, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
// [a, a + n) and [b, b + m) share a byte (n, m >= 1; neither wraps).
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint32_t n, uint32_t b, uint32_t m) {
  return uint64_t(a) < uint64_t(b) + m && uint64_t(b) < uint64_t(a) + n;
}

// kUnit: bytes per dirty bit (4: register words, 64: constant blocks). kFrame: the original's frame size.
//
// One pass, no register saved for it, and only the tests exactness needs. (The first version checked every run in a
// pass of its own and compared the exact ranges: 131 A57 instructions for a call with one short run, where the
// recompiled original takes 152 on average. A second, in one pass but with every pair of ranges tested, still took
// 119. Measured with tools/hot_arm_compare.py and the Switch build's disassembly; none of it showed on the PC.)
//   * the runs are written into the window between the write pointer and the buffer's limit, so that window as a
//     whole is what must not touch the 64 shadow units, the device's two pointer words or the frame word;
//   * a run that does not fit is where the original calls for more space. Whether any run could fail is decided
//     up front from the number of dirty bits alone: n bits make at most n runs, each at most 16 bytes of padding and
//     header besides its words, so with start + 16 n + (bytes of n units) + 12 below the limit every run passes the
//     original's own test and none of them is tested again. Otherwise the call is DECLINED before anything is
//     written (about 1 call in 1000 in a PC run; the original runs, with its call for space). (Handing the rest of
//     the bits to the original at the first run that fails is also exact, but those calls reach a call the guard
//     cannot repeat, so that path would have run unchecked.)
template <class S, uint32_t kUnit, uint32_t kFrame>
[[gnu::always_inline]] inline bool Runs(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kFlush)) [[unlikely]] return false;
  uint64_t m = ctx.r4.u64;
  if (m == 0) [[unlikely]] return false;
  const uint32_t device = ctx.r3.u32, reg0 = ctx.r5.u32, src = ctx.r6.u32, frame = ctx.r1.u32 - kFrame;
  constexpr uint32_t kShadow = 64u * kUnit;  // the shadow bytes 64 dirty bits can name (256 or 4096)
  // No address near the top of the 4 GB, so no sum below wraps.
  if (device > 0xFFFFE000u || frame > 0xFFFFE000u || src > 0xFFFFE000u) [[unlikely]] return false;
  if (kUnit == 64 && (src & 15u)) [[unlikely]] return false;
  // The original's first store, the frame's back chain, comes before it reads anything. Made here before the checks
  // that need the buffer's pointers: should one of them decline, the original starts by storing the same word.
#if !defined(REX_BACK_CHAIN_ELIDE)
  if (!s.Note(frame, 4)) [[unlikely]] return true;
  Store32(::banjo::hot::Raw(base, frame), ctx.r1.u32);  // stwu r1,-frame(r1)
#endif
  const uint32_t start = Load32(base, device + 48), limit = Load32(base, device + 52);
  constexpr uint32_t kWordsPerBit = kUnit / 4;
  const uint32_t bits = uint32_t(__builtin_popcountll(m));
  // Every run fits as the original judges it (above); this also says limit > start + 12.
  if (uint64_t(start) + 16u * bits + 4u * kWordsPerBit * bits + 12u >= limit) [[unlikely]] return false;
  if (limit > 0xFFFFFFE0u || (kUnit == 64 && (start & 3u))) [[unlikely]] return false;
  // Every word written lies in [start + 4, limit + 8): a run is only written when its last word is below limit.
  // That window must not touch the shadow units (they are read while it is written) nor the device's two pointer
  // words (the original reads the limit again for every run and stores the pointer at the end). The frame word
  // needs no test: it is written before everything else, here as there.
  const uint32_t window = limit - start + 8u;
  if (Overlap(start, window, src, kShadow) || Overlap(start, window, device + 48, 8)) [[unlikely]] return false;
  if (::banjo::hot::PhysOff(start) != ::banjo::hot::PhysOff(limit + 7u) ||
      ::banjo::hot::PhysOff(src) != ::banjo::hot::PhysOff(src + kShadow - 1u))
    [[unlikely]] return false;
  s.Hand(kFlush, bits);
  uint8_t* const buffer = ::banjo::hot::Raw(base, start);  // the word the write pointer names
  const uint8_t* const shadow = ::banjo::hot::Raw(base, src);
  uint32_t wp = start;
  uint32_t bit = 0;  // the dirty bit the top of m stands for
  do {
    const uint32_t zeros = uint32_t(__builtin_clzll(m));
    m <<= zeros;
    bit += zeros;
    const uint32_t length = ~m ? uint32_t(__builtin_clzll(~m)) : 64u;
    const uint32_t words = length * kWordsPerBit, bytes = words * 4u;
    // (sub_821FBC70's test, wp + 4 * length < limit, and sub_821FC1C8's, wp + 4 * (16 * blocks + 3) < limit, hold
    // for every run: decided above.)
    uint32_t pads = 0;
    if (kUnit == 64) {
      const uint32_t at = wp & 15u;  // 8: the header lands on 12 already
      pads = at == 4 ? 1u : at == 0 ? 2u : at == 12 ? 3u : 0u;
    }
    const uint32_t run_bytes = 4u * pads + 4u + bytes;
    if (!s.Note(wp + 4u, run_bytes)) [[unlikely]] return true;
    ::banjo::hot::Card(base, wp + 4u, run_bytes);
    uint8_t* d = buffer + (wp - start) + 4;
    for (uint32_t k = 0; k < pads; ++k) {
      Store32(d, 0x80000000u);
      d += 4;
    }
    Store32(d, (((words - 1u) << 16) & 0xFFFF0000u) | (reg0 + bit * kWordsPerBit));
    d += 4;
    const uint8_t* p = shadow + size_t(bit) * kUnit;
    if (bytes <= 64) {
      detail::WithB16([&](auto neon) { detail::CopySmall<decltype(neon)::value>(d, p, bytes); });
    } else {
      std::memcpy(d, p, bytes);
    }
    wp += run_bytes;
    bit += length;
    m = length == 64 ? 0 : m << length;
  } while (m);
  if (!s.Note(device + 48, 4)) [[unlikely]] return true;
  ::banjo::hot::Card(base, device + 48, 4);
  Store32(::banjo::hot::Raw(base, device + 48), wp);
  return true;
}

}  // namespace flush

namespace n_821FBC70 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return flush::Runs<S, 4, 144>(ctx, base, s);
}
}  // namespace n_821FBC70

namespace n_821FC1C8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return flush::Runs<S, 64, 176>(ctx, base, s);
}
}  // namespace n_821FC1C8

// XAudio's per-voice state-variable filter, sub_82B6B258 (banjo-nx 2026-10-23, the user's request: hand-optimise the
// audio thread; the hottest guest function of that thread, a fifth of it in the console's city profile).
//   r3 = the filter, r4 = the voice's frame buffer. It calls XAudioFrameBuffer::GetProcessingData (0x8264E7B0), which
//   copies the buffer's words +12, +16, +20 to its stack frame (+80): byte +81 is the channel count, +88 the samples
//   (256 floats a channel, a channel every 1024 bytes). With byte filter+24 set, the six channels' state (low at
//   +32, band at +56, a float each) is zeroed first. Then for each channel and sample, with q at +28, frequency at
//   +80 and the mode at +20 (> 0 high-pass, < 0 low-pass, 0 band-pass):
//     d = x - low; high = -(fma(q, band, -d)); band += freq * high; low += freq * band; x = the mode's output
//   each a float result of a double multiply-add (as the generated code computes fnmsubs / fmadds).
// The original stores band, low and the sample at every sample and reloads q, the frequency, the mode and the buffer
// pointer every time, each a byte-swapped guest access (nothing it writes can alias them: declined otherwise). Here
// the state stays in registers and the channels run side by side, a scalar chain each (ChannelsN). Bit-identical: the
// same double operations in the same order, rounded to float where the original rounds (-0.0 included: the negation
// follows the multiply-add as there); flush to zero off as the original sets it.
// Stores made as the original's (its frame: LR save, the save slot of r31, a local of the copy so 0, the back chain,
// GetProcessingData's three words), so the guard compares everything. Declined: no buffer object, more than 6
// channels, a buffer that overlaps the filter's words or the frame, a range that is not one stretch of memory.
// Scratch not reproduced (hand.txt): r4-r12, f0, f10-f13. r1 ends as it came, r3 = 0.
namespace audio_filter {

[[gnu::always_inline]] inline uint32_t Load32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline float LoadF(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  v = __builtin_bswap32(v);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}
[[gnu::always_inline]] inline void StoreF(uint8_t* p, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
[[gnu::always_inline]] inline void Store32(uint8_t* p, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint32_t n, uint32_t b, uint32_t m) {
  return uint64_t(a) < uint64_t(b) + m && uint64_t(b) < uint64_t(a) + n;
}

template <int kMode, uint32_t N>
[[gnu::always_inline]] inline void ChannelsN(uint8_t* samples, float q, float freq, float* low, float* band) {
  float l[N], b[N];
  for (uint32_t c = 0; c < N; ++c) {
    l[c] = low[c];
    b[c] = band[c];
  }
  // banjo-nx (2026-10-23, batch 6): high = -h with h = float(fma(q, band, -d)) (rounding is symmetric: float(-x) is
  // -float(x)), and freq * high = (-freq) * h exactly, so the band update takes h and -freq: the negation leaves the
  // chain each sample waits on (one instruction of its latency). The same values, -0.0 included; a NaN's sign is the
  // only bit that can differ, as with the reverb (real audio has none).
  const double dq = double(q), dfreq = double(freq), ndfreq = -dfreq;
  for (uint32_t i = 0; i < 256; ++i) {
    for (uint32_t c = 0; c < N; ++c) {
      uint8_t* at = samples + 1024u * c + 4u * i;
      const double d = double(LoadF(at) - l[c]);                        // fsubs
      // renut-ultimate (2026-11-12, port 96): REX_FMADDS, the generated code's form of these (rounded once in single
      // precision; tools/fma_single.py); its negated forms are (-REX_FMADDS), so h keeps its meaning.
      const float h = float(REX_FMADDS(dq, double(b[c]), -d));          // fnmsubs before its negation
      b[c] = float(REX_FMADDS(ndfreq, double(h), double(b[c])));        // fmadds: freq * high + band
      l[c] = float(REX_FMADDS(dfreq, double(b[c]), double(l[c])));      // fmadds
      StoreF(at, kMode > 0 ? -h : kMode < 0 ? l[c] : b[c]);
    }
  }
  for (uint32_t c = 0; c < N; ++c) {
    low[c] = l[c];
    band[c] = b[c];
  }
}

template <int kMode>
[[gnu::always_inline]] inline void Channels(uint8_t* samples, uint32_t nch, float q, float freq, float* low,
                                            float* band) {
  switch (nch) {
  case 1: ChannelsN<kMode, 1>(samples, q, freq, low, band); break;
  case 2: ChannelsN<kMode, 2>(samples, q, freq, low, band); break;
  case 3: ChannelsN<kMode, 3>(samples, q, freq, low, band); break;
  case 4: ChannelsN<kMode, 4>(samples, q, freq, low, band); break;
  case 5: ChannelsN<kMode, 5>(samples, q, freq, low, band); break;
  default: ChannelsN<kMode, 6>(samples, q, freq, low, band); break;
  }
}

template <class S>
[[gnu::always_inline]] inline bool Run(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kAudioFilter)) [[unlikely]] return false;
  const uint32_t self = ctx.r3.u32, fb = ctx.r4.u32, sp = ctx.r1.u32, frame = sp - 112u;
  if (fb == 0 || self > 0xFFFFE000u || fb > 0xFFFFE000u || sp > 0xFFFFE000u || sp < 0x1000u) [[unlikely]]
    return false;
  // GetProcessingData's three words (+12, +16, +20 of the buffer object).
  const uint32_t w0 = Load32(base, fb + 12), w1 = Load32(base, fb + 16), samples = Load32(base, fb + 20);
  const uint32_t nch = (w0 >> 16) & 0xFFu;  // byte +81 of the frame: the word's second byte
  if (nch > 6) [[unlikely]] return false;
  if (::banjo::hot::PhysOff(self + 20) != ::banjo::hot::PhysOff(self + 83) ||
      ::banjo::hot::PhysOff(frame) != ::banjo::hot::PhysOff(sp - 1))
    [[unlikely]] return false;
  const uint32_t bytes = 1024u * nch;
  if (nch) {
    if (samples > 0xFFFFFFFFu - bytes || ::banjo::hot::PhysOff(samples) != ::banjo::hot::PhysOff(samples + bytes - 1) ||
        Overlap(samples, bytes, self + 20, 64) || Overlap(samples, bytes, frame, 112))
      [[unlikely]] return false;
  }
  s.Hand(kAudioFilter, nch);
  // The frame, as the original makes it (each store unless the build elides it).
#if !defined(REX_LR_MOVES_ELIDE)
  if (!s.Note(sp - 8, 4)) [[unlikely]] return true;
  Store32(::banjo::hot::Raw(base, sp - 8), uint32_t(ctx.lr));
#endif
#if !defined(REX_NV_SAVES_ELIDE)
  if (!s.Note(sp - 16, 8)) [[unlikely]] return true;
  std::memset(::banjo::hot::Raw(base, sp - 16), 0, 8);  // r31 is a local of the copy: its save writes 0
#endif
#if !defined(REX_BACK_CHAIN_ELIDE)
  if (!s.Note(frame, 4)) [[unlikely]] return true;
  Store32(::banjo::hot::Raw(base, frame), sp);
#endif
  if (!s.Note(frame + 80, 12)) [[unlikely]] return true;
  ::banjo::hot::Card(base, frame + 80, 12);
  uint8_t* const out = ::banjo::hot::Raw(base, frame + 80);
  Store32(out, w0);
  Store32(out + 4, w1);
  Store32(out + 8, samples);
  uint8_t* const f = ::banjo::hot::Raw(base, self);
  float low[6], band[6];
  if (f[24] != 0) {
    ctx.fpscr.disableFlushMode();
    if (!s.Note(self + 32, 48)) [[unlikely]] return true;
    ::banjo::hot::Card(base, self + 32, 48);
    std::memset(f + 32, 0, 48);  // the constant at 0x820062F8: 0.0f
  }
  if (nch) {
    ctx.fpscr.disableFlushMode();
    for (uint32_t c = 0; c < nch; ++c) {
      low[c] = LoadF(f + 32 + 4 * c);
      band[c] = LoadF(f + 56 + 4 * c);
    }
    const float q = LoadF(f + 28), freq = LoadF(f + 80);
    const int32_t mode = int32_t(Load32(base, self + 20));
    if (!s.Note(samples, bytes) || !s.Note(self + 32, 4 * nch) || !s.Note(self + 56, 4 * nch)) [[unlikely]]
      return true;
    ::banjo::hot::Card(base, samples, bytes);
    ::banjo::hot::Card(base, self + 32, 4 * nch);
    ::banjo::hot::Card(base, self + 56, 4 * nch);
    uint8_t* const p = ::banjo::hot::Raw(base, samples);
    if (mode > 0)
      Channels<1>(p, nch, q, freq, low, band);
    else if (mode < 0)
      Channels<-1>(p, nch, q, freq, low, band);
    else
      Channels<0>(p, nch, q, freq, low, band);
    for (uint32_t c = 0; c < nch; ++c) {
      StoreF(f + 32 + 4 * c, low[c]);
      StoreF(f + 56 + 4 * c, band[c]);
    }
  }
  ctx.r3.u64 = 0;
  return true;
}

}  // namespace audio_filter

namespace n_82B6B258 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return audio_filter::Run(ctx, base, s);
}
}  // namespace n_82B6B258

// XAudio's ramped channel mix, rex_XAudioMixFrameBufferChannel (banjo-nx 2026-10-23, batch 6, the user's request: the
// audio mixer further): the loop of XAUDIO::CRouterEffect::Process, a sixth of the audio thread in the console's city
// profile. r3 = the destination channel, r4 = the source channel (256 big-endian floats each), r5 = the gain at the
// first sample (a vector, address rounded down to 16), r6 = the gain step per sample (likewise). The original (hand
// written VMX): saves r31 at -8(r1) (a local of the copy, so 0: the save writes 0 unless the build elides it), sets the
// flush-to-zero mode, makes the four lanes' gains g0 = gain, g1 = g0 + s, g2 = g0 + 2s, g3 = g0 + (2s + s) and the step
// 4s = 2s + 2s, then for 16 blocks of 64 bytes loads the source's four vectors and the destination's four, computes
// dst_k = src_k * g_k + dst_k (vmaddfp as the generated code's REX_VMADDFP makes it, tools/vmx_float_macros.py: one fused
// multiply-add on AArch64 with REX_VMX_FUSED_MADD (CMake SASRT_VMX_FUSED_MADD, ON), a multiply then an add without it
// and on the PC; port 420) and stores the four, and adds 4s to each gain. Here: the same operations on the same
// values, a block at a time in the same order (all of a block's loads before its stores: the same result where the
// channels overlap), each guest float byte-reversed once,
// the destination's store cards marked once for its 1024 bytes instead of at each vector store. Declined (the copy
// runs): a channel not 16-byte aligned, a range that is not one stretch of memory.
// Scratch not reproduced (hand.txt): r3-r10, v0-v13. r1 ends as it came.
namespace n_rex_XAudioMixFrameBufferChannel {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kXAudioMix)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, gain = ctx.r5.u32 & ~15u, step = ctx.r6.u32 & ~15u;
  if (((dst | src) & 15u) || !detail::Straight(dst, 1024) || !detail::Straight(src, 1024) ||
      !detail::Straight(gain, 16) || !detail::Straight(step, 16)) [[unlikely]]
    return false;
  s.Hand(kXAudioMix, 256);
#if !defined(REX_NV_SAVES_ELIDE)
  {
    const uint32_t slot = ctx.r1.u32 - 8u;  // std r31,-8(r1): the local r31, zero
    if (!s.Note(slot, 8)) [[unlikely]] return true;
    std::memset(::banjo::hot::Raw(base, slot), 0, 8);
  }
#endif
  ctx.fpscr.enableFlushMode();
  if (!s.Note(dst, 1024)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, 1024);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  const uint8_t* p = ::banjo::hot::Raw(base, src);
#if defined(__aarch64__)
  auto load = [](const uint8_t* at) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(at))); };
  auto store = [](uint8_t* at, float32x4_t v) { vst1q_u8(at, vrev32q_u8(vreinterpretq_u8_f32(v))); };
  const float32x4_t sv = load(::banjo::hot::Raw(base, step));
  const float32x4_t s2 = vaddq_f32(sv, sv);
  float32x4_t g0 = load(::banjo::hot::Raw(base, gain));
  float32x4_t g1 = vaddq_f32(g0, sv);
  float32x4_t g2 = vaddq_f32(g0, s2);
  float32x4_t g3 = vaddq_f32(g0, vaddq_f32(s2, sv));
  const float32x4_t s4 = vaddq_f32(s2, s2);
  // Port 420 (2026-11-30; Theft4-NX's fused XAudio mix, its U10 commit 0aff3265): vmaddfp as REX_VMADDFP makes it in
  // this build. With REX_VMX_FUSED_MADD the generated code's vmaddfp is one fused multiply-add (rex_vmaddfp_fused_, one
  // rounding, as the 360's), and the native made a multiply then an add: in the lanes where the two round differently
  // the mix differed from the generated code's. Without the define (SASRT_VMX_FUSED_MADD OFF), the multiply then the
  // add, as before. tools/tests/xaudio_mix_fma_test.cpp checks both forms.
#if defined(REX_VMX_FUSED_MADD)
  auto madd = [](float32x4_t a, float32x4_t g, float32x4_t b) { return vfmaq_f32(b, a, g); };
#else
  auto madd = [](float32x4_t a, float32x4_t g, float32x4_t b) { return vaddq_f32(vmulq_f32(a, g), b); };
#endif
  for (uint32_t block = 0; block < 16; ++block, d += 64, p += 64) {
    const float32x4_t a0 = load(p), a1 = load(p + 16), a2 = load(p + 32), a3 = load(p + 48);
    const float32x4_t b0 = load(d), b1 = load(d + 16), b2 = load(d + 32), b3 = load(d + 48);
    store(d, madd(a0, g0, b0));
    store(d + 16, madd(a1, g1, b1));
    store(d + 32, madd(a2, g2, b2));
    store(d + 48, madd(a3, g3, b3));
    g0 = vaddq_f32(g0, s4);
    g1 = vaddq_f32(g1, s4);
    g2 = vaddq_f32(g2, s4);
    g3 = vaddq_f32(g3, s4);
  }
#else
  // PC: lane by lane, each a float multiply then an add (the build does not contract them; REX_VMADDFP is the unfused
  // form off AArch64 whatever REX_VMX_FUSED_MADD says).
  auto load = [](const uint8_t* at, float out[4]) {
    for (uint32_t k = 0; k < 4; ++k)
      out[k] = audio_filter::LoadF(at + 4 * k);
  };
  float sv[4], g[4][4], s4[4];
  load(::banjo::hot::Raw(base, step), sv);
  load(::banjo::hot::Raw(base, gain), g[0]);
  for (uint32_t k = 0; k < 4; ++k) {
    const float s2 = sv[k] + sv[k];
    g[1][k] = g[0][k] + sv[k];
    g[2][k] = g[0][k] + s2;
    g[3][k] = g[0][k] + (s2 + sv[k]);
    s4[k] = s2 + s2;
  }
  for (uint32_t block = 0; block < 16; ++block, d += 64, p += 64) {
    float a[4][4], b[4][4];
    for (uint32_t v = 0; v < 4; ++v) {
      load(p + 16 * v, a[v]);
      load(d + 16 * v, b[v]);
    }
    for (uint32_t v = 0; v < 4; ++v) {
      for (uint32_t k = 0; k < 4; ++k) {
        const float product = a[v][k] * g[v][k];
        audio_filter::StoreF(d + 16 * v + 4 * k, product + b[v][k]);
        g[v][k] = g[v][k] + s4[k];
      }
    }
  }
#endif
  return true;
}

}  // namespace n_rex_XAudioMixFrameBufferChannel

// ncaa (2026-12-18): the draw census (ncaa_draw_census, off by default; banjo_hot_guest.cpp reports it every 10 s).
// Does the draw-submitting thread hand the engine's per-draw functions the same inputs again and again? If so, their
// results can be remembered (exact: same inputs, same outputs). Per probed function: calls, calls whose r3-r6 equal
// the previous call's, and of those the calls whose object at r3 (its first 128 bytes) is unchanged too. Only the
// first thread to call a function is followed (its later calls from other threads are counted apart), so the
// comparisons are always against that thread's own previous call. Approximate by design: nothing is locked.
namespace census {
bool On();  // ncaa_draw_census (banjo_hot_guest.cpp), read once
enum : uint32_t {
  kP8246A470, kP82469370, kP8246B6C8, kP82466300, kP82472880, kP82469748, kP8247C648, kP8246D838, kP82467DB8,
  kP8245EAE0, kP82469998, kP8245BC48, kP82468FA0, kProbes
};
struct Probe {
  std::atomic<uint64_t> owner{0};
  std::atomic<uint64_t> calls{0}, other_thread{0}, args_same{0}, args_and_object_same{0};
  uint64_t args[4] = {};
  uint8_t object[128] = {};
  bool valid = false;
};
extern Probe g_probes[kProbes];
inline constexpr uint32_t kProbeAddr[kProbes] = {0x8246A470u, 0x82469370u, 0x8246B6C8u, 0x82466300u, 0x82472880u,
                                                 0x82469748u, 0x8247C648u, 0x8246D838u, 0x82467DB8u, 0x8245EAE0u,
                                                 0x82469998u, 0x8245BC48u, 0x82468FA0u};
inline constexpr uint32_t kViewAddr = 0x82467FD8u;
// The camera constants' own census (in n_82467FD8::Native): calls, and calls whose three input matrices (and the
// buffered flag) equal the previous call's.
extern std::atomic<uint64_t> g_view_calls, g_view_same;
// The camera census's state (one for every instantiation of the native, so all its call sites compare alike).
struct ViewState {
  std::atomic<uint64_t> owner{0};
  uint8_t last[3 * 64 + 4] = {};
  bool valid = false;
};
extern ViewState g_view;

[[gnu::always_inline]] inline uint64_t Thread() {
#if defined(__aarch64__)
  return uint64_t(__builtin_thread_pointer());
#else
  return 1;
#endif
}
// A guest address whose 128 bytes a probe may read: the heap's and the physical views' ranges the game's objects use.
[[gnu::always_inline]] inline bool Readable(uint32_t ea) {
  return ea >= 0x40000000u && ea <= 0xFFFFFF00u && (ea & 3u) == 0;
}
template <uint32_t P>
[[gnu::noinline, gnu::cold]] void Count(PPCContext& ctx, uint8_t* base) {
  Probe& p = g_probes[P];
  const uint64_t me = Thread();
  uint64_t owner = p.owner.load(std::memory_order_relaxed);
  if (owner == 0 && p.owner.compare_exchange_strong(owner, me, std::memory_order_relaxed)) owner = me;
  if (owner != me) {
    p.other_thread.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  p.calls.fetch_add(1, std::memory_order_relaxed);
  const uint64_t a[4] = {ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32};
  const bool same_args = p.valid && std::memcmp(a, p.args, sizeof a) == 0;
  std::memcpy(p.args, a, sizeof a);
  const uint32_t obj = ctx.r3.u32;
  if (Readable(obj)) {
    const uint8_t* src = base + obj;
    if (same_args) {
      p.args_same.fetch_add(1, std::memory_order_relaxed);
      if (std::memcmp(src, p.object, 128) == 0) p.args_and_object_same.fetch_add(1, std::memory_order_relaxed);
    }
    std::memcpy(p.object, src, 128);
  } else if (same_args) {
    p.args_same.fetch_add(1, std::memory_order_relaxed);
  }
  p.valid = true;
}
}  // namespace census

// The probes themselves (hand.txt `prefetch`: they always decline, so the generated copy runs every call).
#define NCAA_CENSUS_PROBE(addr)                                                                               \
  namespace n_##addr {                                                                                        \
  template <class S>                                                                                          \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { \
    if (census::On()) [[unlikely]] census::Count<census::kP##addr>(ctx, base);                               \
    return false;                                                                                             \
  }                                                                                                           \
  }
NCAA_CENSUS_PROBE(8246A470)
NCAA_CENSUS_PROBE(82469370)
NCAA_CENSUS_PROBE(8246B6C8)
NCAA_CENSUS_PROBE(82466300)
NCAA_CENSUS_PROBE(82472880)
NCAA_CENSUS_PROBE(82469748)
NCAA_CENSUS_PROBE(8247C648)
NCAA_CENSUS_PROBE(8246D838)
NCAA_CENSUS_PROBE(82467DB8)
NCAA_CENSUS_PROBE(8245EAE0)
NCAA_CENSUS_PROBE(82469998)
NCAA_CENSUS_PROBE(8245BC48)
NCAA_CENSUS_PROBE(82468FA0)
#undef NCAA_CENSUS_PROBE

// sub_82467FD8 (NCAA 2014): the per-draw camera constants. Loads three matrices A, B, C through three globals, and
// uploads 36 vectors: (A*B)*C, C, B, inv(B), inv(C), inv(B) transposed, A, A*B, inv(A) transposed. The recompiled
// function passes each matrix to the inverse through guest memory and r4-r10, and keeps every result on its stack;
// here they stay in registers and only what leaves the function is stored (nothing below the caller's r1 but what the
// two callees are handed). Calls (hand.txt calls=): sub_82468580 (buffer of 144 words), sub_82469020, sub_82468ED8.
namespace n_82467FD8 {

[[gnu::always_inline]] inline void Load4(uint8_t* base, uint32_t p, PPCVRegister* out) {
  for (uint32_t i = 0; i < 4; ++i) {
    const uint32_t ea = (p + i * 16u) & ~0xFu;
    simde_mm_store_si128((simde__m128i*)out[i].u8, REX_BSWAP128(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(ea))));
  }
}

// One row of m * n: the row's x, y, z, w splats against n's rows, in the original's operand order (zFirst: the
// third multiply-add takes the matrix row first; yFirst the second).
template <bool yMatrixFirst, bool zMatrixFirst>
[[gnu::always_inline]] inline void Row(const PPCVRegister& m, const PPCVRegister* n, PPCVRegister& out) {
  const simde__m128i r = simde_mm_load_si128((const simde__m128i*)m.u8);
  const simde__m128 x = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(r, 0xFF));
  const simde__m128 y = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(r, 0xAA));
  const simde__m128 z = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(r, 0x55));
  const simde__m128 w = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(r, 0x00));
  const simde__m128 n0 = simde_mm_load_ps(n[0].f32), n1 = simde_mm_load_ps(n[1].f32);
  const simde__m128 n2 = simde_mm_load_ps(n[2].f32), n3 = simde_mm_load_ps(n[3].f32);
  simde__m128 a = simde_mm_mul_ps(x, n0);
  if constexpr (yMatrixFirst) a = REX_VMADDFP(n1, y, a);
  else a = REX_VMADDFP(y, n1, a);
  if constexpr (zMatrixFirst) a = REX_VMADDFP(n2, z, a);
  else a = REX_VMADDFP(z, n2, a);
  a = REX_VMADDFP(w, n3, a);
  simde_mm_store_ps(out.f32, a);
}

// vmrghw / vmrglw as the original chains them over (row0, row2) and (row1, row3).
[[gnu::always_inline]] inline void Transpose(const PPCVRegister* in, PPCVRegister* out) {
  const auto load = [](const PPCVRegister& v) { return simde_mm_load_si128((const simde__m128i*)v.u8); };
  const simde__m128i i0 = load(in[0]), i1 = load(in[1]), i2 = load(in[2]), i3 = load(in[3]);
  const simde__m128i h0 = simde_mm_unpackhi_epi32(i2, i0), l0 = simde_mm_unpacklo_epi32(i2, i0);
  const simde__m128i h1 = simde_mm_unpackhi_epi32(i3, i1), l1 = simde_mm_unpacklo_epi32(i3, i1);
  simde_mm_store_si128((simde__m128i*)out[0].u8, simde_mm_unpackhi_epi32(h1, h0));
  simde_mm_store_si128((simde__m128i*)out[1].u8, simde_mm_unpacklo_epi32(h1, h0));
  simde_mm_store_si128((simde__m128i*)out[2].u8, simde_mm_unpackhi_epi32(l1, l0));
  simde_mm_store_si128((simde__m128i*)out[3].u8, simde_mm_unpacklo_epi32(l1, l0));
}

template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kViewConstants)) [[unlikely]] return false;
  s.Hand(kViewConstants, 576);
  constexpr uint32_t kGlobals = 0x83E90000u;
  const uint32_t owner_a = REX_LOAD_D_U32(kGlobals, 6840), owner_b = REX_LOAD_D_U32(kGlobals, 6688);
  const uint32_t owner_c = REX_LOAD_D_U32(kGlobals, 10148);
  // 36 vectors in upload order.
  PPCVRegister out[36];
  PPCVRegister* const wvp = out;
  PPCVRegister* const c = out + 4;
  PPCVRegister* const b = out + 8;
  PPCVRegister* const a = out + 24;
  PPCVRegister* const ab = out + 28;
  Load4(base, REX_LOAD_D_U32(owner_a, 76), a);
  Load4(base, REX_LOAD_D_U32(owner_b, 76), b);
  Load4(base, REX_LOAD_D_U32(owner_c, 76), c);
  if (census::On()) [[unlikely]] {
    // ncaa (2026-12-18): are the three matrices (and the buffered flag) the previous call's? Followed on one thread.
    census::ViewState& v = census::g_view;
    const uint64_t me = census::Thread();
    uint64_t o = v.owner.load(std::memory_order_relaxed);
    if (o == 0 && v.owner.compare_exchange_strong(o, me, std::memory_order_relaxed)) o = me;
    if (o == me) {
      uint8_t now[3 * 64 + 4];
      std::memcpy(now, a, 64);
      std::memcpy(now + 64, b, 64);
      std::memcpy(now + 128, c, 64);
      const uint32_t flag = REX_LOAD_D_U32(kGlobals, 3200);
      std::memcpy(now + 192, &flag, 4);
      census::g_view_calls.fetch_add(1, std::memory_order_relaxed);
      if (v.valid && std::memcmp(now, v.last, sizeof now) == 0)
        census::g_view_same.fetch_add(1, std::memory_order_relaxed);
      std::memcpy(v.last, now, sizeof now);
      v.valid = true;
    }
  }
  ctx.fpscr.enableFlushMode();
  Row<true, false>(a[0], b, ab[0]);
  Row<false, false>(a[1], b, ab[1]);
  Row<false, true>(a[2], b, ab[2]);
  Row<false, true>(a[3], b, ab[3]);
  for (int i = 0; i < 4; ++i) Row<false, true>(ab[i], c, wvp[i]);
  detail::Inverse4x4(ctx, b, out + 12);
  detail::Inverse4x4(ctx, c, out + 16);
  Transpose(out + 12, out + 20);
  PPCVRegister inv_a[4];
  detail::Inverse4x4(ctx, a, inv_a);
  Transpose(inv_a, out + 32);

  const uint32_t sp = ctx.r1.u32, frame = sp - 960u;
  uint32_t dst;
  const bool buffered = static_cast<int32_t>(REX_LOAD_D_U32(kGlobals, 3200)) == 1;
  if (buffered) {
    if (!s.Note(frame, 4u) || !s.Note(frame + 96u, 4u)) return true;
    REX_STORE_D_U32_C(frame, 0, sp);
    REX_STORE_D_U32_C(frame, 96, 0u);  // sub_82467DA8
    ctx.r1.u32 = frame;
    ctx.r3.u64 = frame + 96u;
    ctx.r4.u64 = 144;
    C::sub_82468580(ctx, base, s);
    if (s.Stopped()) return true;
    dst = ctx.r3.u32;
    if (!s.Note(kGlobals + 10264u, 4u)) return true;
    const uint32_t holder = REX_LOAD_D_U32(kGlobals, 10264);
    if (!s.Note(holder, 4u)) return true;
    REX_STORE_D_U32_C(holder, 0, dst);
  } else {
    const uint32_t flags = REX_LOAD_D_U32(kGlobals, 11392);
    if (!(flags & 1u)) {
      if (!s.Note(kGlobals + 11392u, 4u)) return true;
      REX_STORE_D_U32_C(kGlobals, 11392, flags | 1u);
    }
    if (!s.Note(frame, 4u)) return true;
    REX_STORE_D_U32_C(frame, 0, sp);
    ctx.r1.u32 = frame;
    dst = kGlobals + 10816u;
  }
  for (uint32_t i = 0; i < 36; ++i) {
    const uint32_t ea = (dst + i * 16u) & ~0xFu;
    if (!s.Note(ea, 16u)) return true;
    REX_CARD(ea), simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea),
                                       REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)out[i].u8)));
  }
  ctx.r3.u64 = 0;
  ctx.r4.u64 = dst;
  ctx.r5.u64 = 36;
  if (buffered) C::sub_82469020(ctx, base, s);
  else C::sub_82468ED8(ctx, base, s);
  ctx.r1.u32 = sp;
  return true;
}

}  // namespace n_82467FD8

// sub_82469110: the per-slot flush. Bits 1..44 of the u64 at device + 624 each name one slot: its bit is cleared, then
// sub_82494DB0(type, resource) gives the value sub_824691B0(device, state, value) takes, from the slot's 20-byte entry
// (device + 620, type at +12, state at +8) and the resource word at device + 636. The recompiled function tries all 44
// bits, reading the u64 for each; here only the set ones are visited. The u64 is read again after every call, so a bit a
// callee sets above the current one is still taken. Calls (hand.txt calls=): sub_82494DB0, sub_824691B0.
namespace n_82469110 {

template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kSlotFlush)) [[unlikely]] return false;
  s.Hand(kSlotFlush, 1);
  const uint32_t device = ctx.r3.u32, sp = ctx.r1.u32, frame = sp - 128u;
  if (!s.Note(frame, 4u)) return true;
  REX_CHAIN_STORE(REX_STORE_U32(frame, sp));
  ctx.r1.u32 = frame;
  if (REX_LOAD_D_U64(device, 624) != 0) {
    constexpr uint64_t kSlots = 0x00001FFFFFFFFFFEull;  // bits 1..44
    uint32_t next = 1;
    for (;;) {
      const uint64_t mask = REX_LOAD_D_U64(device, 624);
      const uint64_t left = next < 45u ? mask & kSlots & (~0ull << next) : 0;
      if (left == 0) {
        // The registers as the original's last, empty iteration leaves them.
        if (next < 45u) {
          ctx.r10.u64 = mask;
          ctx.r9.u64 = 0;
        }
        break;
      }
      const uint32_t bit = uint32_t(__builtin_ctzll(left)), at = bit - 1u;
      ctx.r9.u64 = mask & ~(1ull << bit);
      if (!s.Note(device + 624u, 8u)) return true;
      REX_STORE_D_U64_C(device, 624, ctx.r9.u64);
      PPCRegister type, value;
      value.u64 = REX_LOAD_D_U32(device + 636u + at * 4u, 0);
      ctx.r10.u64 = uint64_t(REX_LOAD_D_U32(device, 620)) + 20u + at * 20u;
      type.u64 = REX_LOAD_D_U32(ctx.r10.u32, 12);
      // The copy takes r3 and r4 as arguments or through ctx, as the post-codegen passes wrote it; the result is r3.
      if constexpr (requires { C::sub_82494DB0(ctx, base, s, type, value); }) {
        C::sub_82494DB0(ctx, base, s, type, value);
      } else {
        ctx.r3.u64 = type.u64;
        ctx.r4.u64 = value.u64;
        C::sub_82494DB0(ctx, base, s);
        type.u64 = ctx.r3.u64;
      }
      if (s.Stopped()) return true;
      ctx.r4.u64 = REX_LOAD_D_U32(ctx.r10.u32, 8);
      ctx.r5.u64 = type.u64;
      ctx.r3.u64 = device;
      C::sub_824691B0(ctx, base, s);
      if (s.Stopped()) return true;
      next = bit + 1u;
    }
  }
  ctx.r1.u32 = sp;
  return true;
}

}  // namespace n_82469110

// ncaa (2026-12-20): the skeletal animation math and the draw record of the draw-submitting thread.
#include "cpu/hot/ncaa_hand_anim.h"
// ncaa (2026-12-25): exact-instruction XDK 2.0.21250 library natives (memmove, byte/word memcpy, memcmp).
#include "cpu/hot/ncaa_sdk_natives.h"
// ncaa (2026-12-27): perf19 genuine leaf & compute hand-written natives (0 indirect calls, SSASR_MEMBER_REFS_HAND=1).
#include "cpu/hot/ncaa_hand_perf19.h"
// ncaa (2026-12-28): perf21 Batch 2 pure-leaf natives (83654158 RefPack compress, 83175DE8 anim blend, 82BBCA08 resampler).
#include "cpu/hot/ncaa_hand_perf21.h"

}  // namespace banjo::hand

// Port (2026-12-17, the user: "put PGR4's new library natives in Katamari"): the XDK library natives of Project Gotham Racing 4
// (C runtime, XAudio, XAudio2 / XMA, Direct3D's XGraphics) for the functions that are the same instructions in this game,
// ported by tools/port_natives.py (cpu/hot/sdk/katamari_sdk_natives.h; their lines are the end of hand.txt). Kill switch:
// CMake RENUT_KATAMARI_SDK_NATIVES (ON); OFF leaves declining wrappers, so the recompiled originals run.
#include "cpu/hot/sdk/katamari_sdk_natives.h"
