// NCAA 2014-nx (2026-12-25): exact-instruction XDK 2.0.21250 library natives from out/natives_found.csv (sure=yes).
// All three are pure leaf functions with zero guest calls and zero game-specific table addresses.
#pragma once

// sub_82FF5EE0 - XDK C runtime memmove (exact match to Bangai-O 82424250): delegates dst < src to memcpy n_82C111C0.
namespace n_82FF5EE0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const int32_t dst = ctx.r3.s32, src = ctx.r4.s32;
  if (dst == src) return true;
  if (dst > src) return false;
  return n_82C111C0::Native(ctx, base, s);
}
}  // namespace n_82FF5EE0

// sub_82FF6E88 - XDK C runtime byte/word memcpy (exact match to Blur 82954218).
namespace n_82FF6E88 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const uint64_t d64 = ctx.r3.u64, s64 = ctx.r4.u64, n64 = ctx.r5.u64;
  if (n64 >= 0x80000000ull) [[unlikely]] return false;
  const uint32_t d = uint32_t(d64), src = uint32_t(s64), n = uint32_t(n64);
  if (n != 0) {
    if (!detail::Straight(d, n) || !detail::Straight(src, n)) [[unlikely]] return false;
    if (uint32_t(d - src) - 1u < n - 1u) [[unlikely]] return false;
  }
  const uint32_t mis = d & 3u;
  const uint32_t head = mis ? (n < 4u - mis ? n : 4u - mis) : 0u;
  const uint32_t words = (n - head) >> 2;
  s.Hand(kMemcpy, n);
  uint32_t last = 0;
  if (words != 0) {
    const uint8_t* q = ::banjo::hot::Raw(base, src + head + 4u * (words - 1u));
    last = uint32_t(q[0]) << 24 | uint32_t(q[1]) << 16 | uint32_t(q[2]) << 8 | uint32_t(q[3]);
  }
  if (n != 0) {
    if (!s.Note(d, n)) [[unlikely]] return true;
    ::banjo::hot::Card(base, d, n);
    uint8_t* dp = ::banjo::hot::Raw(base, d);
    const uint8_t* sp = ::banjo::hot::Raw(base, src);
    if (n <= 64u)
      detail::CopySmall(dp, sp, n);
    else if (n <= 128u)
      detail::CopyMedium(dp, sp, n);
    else
      std::memmove(dp, sp, n);
  }
  ctx.r4.u64 = s64 + n64;
  ctx.r5.u64 = n64 - head;
  ctx.r6.u64 = d64 + n64;
  if (words != 0) {
    ctx.r7.u64 = last;
    if ((src + head) & 3u) {
      ctx.r8.u64 = (last >> 8) & 0xFFu;
      ctx.r9.u64 = (last >> 16) & 0xFFu;
      ctx.r10.u64 = last >> 24;
    }
  }
  return true;
}
}  // namespace n_82FF6E88

// sub_839D8D60 - XDK C runtime memcmp (exact match to PGR4 828E2C00).
namespace n_839D8D60 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32, n = ctx.r5.u32;
  uint32_t i = 0;
  if (n >= 8u) {
    for (uint32_t blk = 0; blk < (n >> 3); ++blk, i += 8u) {
      uint32_t k = 0;
      for (; k < 8u; ++k) {
        if (*::banjo::hot::Raw(base, a + i + k) != *::banjo::hot::Raw(base, b + i + k)) break;
      }
      if (k < 8u) {
        ctx.r3.s64 = (*::banjo::hot::Raw(base, a + i + k) < *::banjo::hot::Raw(base, b + i + k)) ? -1 : 1;
        return true;
      }
    }
  }
  for (uint32_t t = (n < 8u) ? n : (n & 7u); t != 0; --t, ++i) {
    const uint64_t ca = *::banjo::hot::Raw(base, a + i);
    const uint64_t cb = *::banjo::hot::Raw(base, b + i);
    if (ca != cb || t == 1u) {
      ctx.r3.u64 = ca - cb;
      return true;
    }
  }
  ctx.r3.s64 = 0;
  return true;
}
}  // namespace n_839D8D60

// sub_82FF6370 - XDK C runtime memchr (exact match to PGR3 8247B9F0).
namespace n_82FF6370 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  if (n > 0x7FFFFFFFu) [[unlikely]] return false;
  const int32_t c = ctx.r4.s32;
  const uint32_t p0 = ctx.r3.u32;
  uint32_t b = 0, i = 0;
  bool hit = false;
  for (; i < n; ++i) {
    b = *::banjo::hot::Raw(base, p0 + i);
    if (int32_t(b) == c) {
      hit = true;
      break;
    }
  }
  ctx.r5.s64 = ctx.r5.s64 - 1;
  ctx.r6.u64 = b;
  if (hit)
    ctx.r3.u32 = p0 + i;
  else
    ctx.r3.s64 = 0;
  return true;
}
}  // namespace n_82FF6370

// sub_8300C530 - XDK C runtime strrchr (exact match to PGR3 8247C0F0).
namespace n_8300C530 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  uint32_t p = ctx.r3.u32;
  const int32_t c = ctx.r4.s32;
  if (c == 0) {
    while (*::banjo::hot::Raw(base, p) != 0) ++p;
    ctx.r3.u32 = p;
    return true;
  }
  bool found = false;
  uint32_t last = 0;
  for (;; ++p) {
    const uint32_t b = *::banjo::hot::Raw(base, p);
    if (int32_t(b) == c) {
      found = true;
      last = p;
    } else if (b == 0) {
      break;
    }
  }
  if (found)
    ctx.r3.u32 = last;
  else
    ctx.r3.s64 = 0;
  return true;
}
}  // namespace n_8300C530

// sub_82FFDA58 - XDK C runtime wcsncmp (exact match to PGR3 8247E650).
namespace n_82FFDA58 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  auto r16 = [&](uint32_t ea) -> uint32_t {
    const uint8_t* p = ::banjo::hot::Raw(base, ea);
    return (uint32_t(p[0]) << 8) | uint32_t(p[1]);
  };
  uint32_t i = 0;
  for (uint32_t m = n - 1u; m != 0; --m, ++i) {
    const uint32_t ca = r16(a + 2u * i);
    if (ca == 0 || ca != r16(b + 2u * i)) break;
  }
  ctx.r3.u64 = uint64_t(r16(a + 2u * i)) - uint64_t(r16(b + 2u * i));
  return true;
}
}  // namespace n_82FFDA58

// sub_83003E90 - XDK C runtime round-to-nearest-even by 2^52 trick (exact match to PGR3 82486E80).
namespace n_83003E90 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  double c = 0.0;
  uint64_t cb = 0x4330000000000000ull;
  std::memcpy(&c, &cb, 8);
  const double x = ctx.f1.f64;
  ctx.fpscr.disableFlushMode();
  ctx.f4.u64 = 0;
  ctx.f5.f64 = c;
  PPCCRRegister cr0{};
  cr0.compare(x, 0.0);
  if (cr0.eq) return true;
  uint64_t xb = 0;
  std::memcpy(&xb, &x, 8);
  xb &= ~0x8000000000000000ull;
  double f6 = 0.0;
  std::memcpy(&f6, &xb, 8);
  ctx.f6.f64 = f6;
  cr0.compare(f6, c);
  if (!cr0.lt) return true;
  volatile double mid;
  cr0.compare(x, 0.0);
  if (cr0.lt) {
    mid = x - c;
    ctx.f4.f64 = mid;
    ctx.f1.f64 = mid + c;
  } else {
    mid = x + c;
    ctx.f4.f64 = mid;
    ctx.f1.f64 = mid - c;
  }
  return true;
}
}  // namespace n_83003E90
