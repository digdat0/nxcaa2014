// NCAA 2014-nx (2026-12-28): perf21 Batch 2 pure-leaf hand-written natives (0 indirect calls, 0 direct calls).
// Driven by Switch console sample counts in app/generated/hot/n_*.h:
//   1. sub_83654158 (460 samples): EA RefPack LZ77 compressor (64-bit XOR+ctzll match length, bulk card mark)
//   2. sub_82BBCA08 (299 samples): Audio linear resampler (direct float fmaf, zero stack round-trips in Fast)
//   3. sub_83175DE8 (173 samples): EA animation additive bone blender (direct scalar weight/mask loads, skip masked-off quats)
#pragma once

// -----------------------------------------------------------------------------
// 1. sub_83654158 (460 Switch samples, pure 0-call leaf)
// EA RefPack LZ77 compressor (runs heavily on guest workers 82A238B0).
// Replaces byte-by-byte matchlen (83654070) with 64-bit XOR + ctzll,
// direct host pointers for input/output, and bulk card marking at exit.
// -----------------------------------------------------------------------------
namespace n_83654158 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t st_ea = ctx.r3.u32;
  const uint32_t work_ea = ctx.r4.u32;
  const uint32_t src_len = Ld32(base, st_ea + 20u);
  // Rare >=16MB path uses 4-byte header helper 83653968; fall back to localized copy.
  if (src_len >= 0x01000000u) return false;

  const uint32_t mode_idx = Ld32(base, st_ea + 16u);
  const uint32_t out_base_ea = Ld32(base, st_ea + 44u);
  const uint32_t src_base_ea = Ld32(base, st_ea + 40u);

  // Mirror original stack frame chain + saved out_base at nsp+80 for 100% guard parity.
  uint32_t sp;
  if (!EnterFrame(ctx, base, s, 240u, sp)) return true;
  if (!St32(base, s, ctx.r1.u32 + 80u, out_base_ea)) return true;

  const uint32_t tbl_ea = 0x82271CA0u + (mode_idx << 3);
  const int32_t comp_level = static_cast<int32_t>(Ld32(base, tbl_ea));
  const uint32_t win_mask = Ld32(base, tbl_ea + 4u);
  const uint32_t chain_ea = work_ea + 65536u;

  // Write 5-byte RefPack header: 0x10FB + 3-byte big-endian src_len.
  uint8_t* const out_base = base + out_base_ea;
  uint8_t* out = out_base;
  if (!s.Note(out_base_ea, 5u)) return true;
  out[0] = 0x10u;
  out[1] = 0xFBu;
  out[2] = static_cast<uint8_t>((src_len >> 16) & 0xFFu);
  out[3] = static_cast<uint8_t>((src_len >> 8) & 0xFFu);
  out[4] = static_cast<uint8_t>(src_len & 0xFFu);
  out += 5;

  // Zero 65536-byte hash table (16384 x 32-bit words; original passes r5=16384 words to memset_u32 82B737B0).
  if (!s.Note(work_ea, 65536u)) return true;
  std::memset(base + work_ea, 0, 65536u);
  MarkCardsRange<S>(base, work_ea, 65536u);

  const uint8_t* const src_base = base + src_base_ea;
  const uint8_t* cur = src_base;
  const uint8_t* lit_start = src_base;
  int32_t rem = static_cast<int32_t>(src_len) - 4;
  uint64_t lit_cnt = 0;

  auto hash3 = [](const uint8_t* p) -> uint32_t {
    uint32_t h = (uint32_t(p[0]) << 5) + uint32_t(p[0]) + uint32_t(p[1]);
    h = (h << 5) + h + uint32_t(p[2]);
    return (h & 0x3FFFu) << 2;
  };

  auto matchlen = [](const uint8_t* a, const uint8_t* b, uint64_t limit) -> uint64_t {
    uint64_t n = 0;
    while (n + 8u <= limit) {
      uint64_t va, vb;
      std::memcpy(&va, a + n, 8);
      std::memcpy(&vb, b + n, 8);
      const uint64_t diff = va ^ vb;
      if (diff != 0) {
        return n + static_cast<uint64_t>(__builtin_ctzll(diff) >> 3);
      }
      n += 8u;
    }
    while (n < limit && a[n] == b[n]) ++n;
    return n;
  };

  while (rem >= 0) {
    uint64_t max_len = static_cast<uint64_t>(rem < 1028 ? rem : 1028);
    if (comp_level >= 2 && max_len > 67u) max_len = 67u;

    const uint32_t h_off = hash3(cur);
    const uint32_t head_pos = Ld32(base, work_ea + h_off);
    const int32_t min_pos_s = static_cast<int32_t>(static_cast<uint32_t>(cur - src_base) - win_mask);
    const uint32_t min_pos = min_pos_s > 1 ? static_cast<uint32_t>(min_pos_s) : 1u;

    uint32_t cand = head_pos;
    uint64_t best_len = 2u;
    uint64_t best_cost = 2u;
    uint32_t best_dist = 0u;

    while (cand >= min_pos) {
      const uint32_t next_cand = Ld32(base, chain_ea + ((cand & win_mask) << 2));
      if (next_cand >= min_pos) {
        __builtin_prefetch(src_base + next_cand + best_len, 0, 0);
        __builtin_prefetch(base + chain_ea + ((next_cand & win_mask) << 2), 0, 0);
      }
      const uint8_t* m = src_base + cand;
      if (cur[best_len] == m[best_len]) {
        const uint64_t mlen = matchlen(cur, m, max_len);
        const uint32_t dist = static_cast<uint32_t>(cur - m) - 1u;
        uint64_t cost;
        if (dist < 1024u && mlen <= 10u) cost = 2u;
        else if (dist < 16384u && mlen <= 67u) cost = 3u;
        else cost = 4u;
        if (mlen - cost + 4u > best_len - best_cost + 4u) {
          best_len = mlen;
          best_cost = cost;
          best_dist = dist;
          if (mlen >= 1028u) break;
        }
      }
      cand = next_cand;
    }

    if (best_cost < best_len && rem >= 4) {
      // Flush literal runs of 4..112 bytes.
      while (lit_cnt > 3u) {
        uint64_t chunk = lit_cnt & ~3ull;
        if (chunk > 112u) chunk = 112u;
        const uint32_t out_ea = static_cast<uint32_t>(out - base);
        if (!s.Note(out_ea, static_cast<uint32_t>(1u + chunk))) return true;
        *out++ = static_cast<uint8_t>((chunk >> 2) - 33u);
        std::memcpy(out, lit_start, static_cast<size_t>(chunk));
        out += chunk;
        lit_start += chunk;
        lit_cnt -= chunk;
      }
      const uint32_t out_ea = static_cast<uint32_t>(out - base);
      if (!s.Note(out_ea, static_cast<uint32_t>(best_cost + lit_cnt))) return true;
      if (best_cost == 2u) {
        out[0] = static_cast<uint8_t>(((best_dist >> 3) & 0xE0u) + (((best_len & 0xFFu) - 3u) << 2) + (lit_cnt & 0xFFu));
        out[1] = static_cast<uint8_t>(best_dist & 0xFFu);
        out += 2;
      } else if (best_cost == 3u) {
        out[0] = static_cast<uint8_t>(best_len + 124u);
        out[1] = static_cast<uint8_t>(((best_dist >> 8) & 0xFFu) + ((lit_cnt << 6) & 0xC0u));
        out[2] = static_cast<uint8_t>(best_dist & 0xFFu);
        out += 3;
      } else {
        out[0] = static_cast<uint8_t>((((best_len - 5u) >> 6) & 0xFCu) + ((best_dist >> 12) & 0xF0u) + (lit_cnt & 0xFFu) - 64u);
        out[1] = static_cast<uint8_t>((best_dist >> 8) & 0xFFu);
        out[2] = static_cast<uint8_t>(best_dist & 0xFFu);
        out[3] = static_cast<uint8_t>((best_len - 5u) & 0xFFu);
        out += 4;
      }
      if (lit_cnt > 0u) {
        std::memcpy(out, lit_start, static_cast<size_t>(lit_cnt));
        out += lit_cnt;
        lit_cnt = 0;
      }

      if (comp_level == 0) {
        uint32_t pos = static_cast<uint32_t>(cur - src_base);
        for (uint32_t k = 0; k < static_cast<uint32_t>(best_len); ++k) {
          const uint32_t ho = hash3(cur);
          const uint32_t prev = Ld32(base, work_ea + ho);
          if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {
            REX_STORE_U32(chain_ea + ((pos & win_mask) << 2), prev);
            REX_STORE_U32(work_ea + ho, pos);
          } else {
            if (!St32(base, s, chain_ea + ((pos & win_mask) << 2), prev)) return true;
            if (!St32(base, s, work_ea + ho, pos)) return true;
          }
          ++cur;
          ++pos;
        }
        lit_start = cur;
        rem -= static_cast<int32_t>(best_len);
      } else {
        if (comp_level == 3 || comp_level == 1 || (cand & 3u) == 0u) {
          const uint32_t prev = (comp_level == 3) ? 0u : Ld32(base, work_ea + h_off);
          const uint32_t pos = static_cast<uint32_t>(cur - src_base);
          if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {
            REX_STORE_U32(chain_ea + ((pos & win_mask) << 2), prev);
            REX_STORE_U32(work_ea + h_off, pos);
          } else {
            if (!St32(base, s, chain_ea + ((pos & win_mask) << 2), prev)) return true;
            if (!St32(base, s, work_ea + h_off, pos)) return true;
          }
        }
        cur += best_len;
        rem -= static_cast<int32_t>(best_len);
        lit_start = cur;
      }
    } else {
      const uint32_t pos = static_cast<uint32_t>(cur - src_base);
      ++lit_cnt;
      ++cur;
      --rem;
      if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {
        REX_STORE_U32(chain_ea + ((pos & win_mask) << 2), head_pos);
        REX_STORE_U32(work_ea + h_off, pos);
      } else {
        if (!St32(base, s, chain_ea + ((pos & win_mask) << 2), head_pos)) return true;
        if (!St32(base, s, work_ea + h_off, pos)) return true;
      }
    }
  }

  // Final trailing literals + RefPack EOF marker (0xFC + rem_lit).
  uint64_t tail = static_cast<uint64_t>(static_cast<int64_t>(rem + 4)) + lit_cnt;
  while (tail > 3u) {
    uint64_t chunk = tail & ~3ull;
    if (chunk > 112u) chunk = 112u;
    const uint32_t out_ea = static_cast<uint32_t>(out - base);
    if (!s.Note(out_ea, static_cast<uint32_t>(1u + chunk))) return true;
    *out++ = static_cast<uint8_t>((chunk >> 2) - 33u);
    std::memcpy(out, lit_start, static_cast<size_t>(chunk));
    out += chunk;
    lit_start += chunk;
    tail -= chunk;
  }
  {
    const uint32_t out_ea = static_cast<uint32_t>(out - base);
    if (!s.Note(out_ea, static_cast<uint32_t>(1u + tail))) return true;
    *out++ = static_cast<uint8_t>(tail - 4u);
    if (tail > 0u) {
      std::memcpy(out, lit_start, static_cast<size_t>(tail));
      out += tail;
    }
  }

  const uint32_t comp_bytes = static_cast<uint32_t>(out - out_base);
  MarkCardsRange<S>(base, out_base_ea, comp_bytes);
  if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {
    MarkCardsRange<S>(base, chain_ea, (win_mask + 1u) << 2);
  }

  const uint32_t prev_out = Ld32(base, st_ea + 44u);
  const uint32_t prev_in = Ld32(base, st_ea + 40u);
  const uint32_t rem_in = Ld32(base, st_ea + 20u);
  if (!St32(base, s, st_ea + 24u, comp_bytes)) return true;
  if (!St32(base, s, st_ea + 44u, prev_out + comp_bytes)) return true;
  if (!St32(base, s, st_ea + 20u, 0u)) return true;
  if (!St32(base, s, st_ea + 40u, prev_in + rem_in)) return true;
  if (!St64(base, s, st_ea + 32u, static_cast<uint64_t>(comp_bytes))) return true;
  ctx.r1.u32 = sp;
  return true;
}
}  // namespace n_83654158

// -----------------------------------------------------------------------------
// 2. sub_83175DE8 (173 Switch samples, pure 0-call leaf)
// EA Animation additive bone blender (translation + quaternion + scale).
// Eliminates 7x REX_SHUFFLE_TABLE unaligned loads and 40+ PPCVRegister spills per bone,
// and skips quaternion normalization + multiply when the rotation mask byte is 0.
// -----------------------------------------------------------------------------
namespace n_83175DE8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t count = ctx.r6.u32;
  if (count == 0u) return true;

  const uint32_t r3 = ctx.r3.u32;
  const uint32_t r4 = ctx.r4.u32;
  uint32_t w_ea = ctx.r5.u32;

  const uint32_t dst_off16 = Ld16(base, r3 + 28u);
  const uint32_t dst_hdr = Ld32(base, r3 + 20u);
  const uint32_t dst_base_off = Ld32(base, dst_hdr - (Ld32(base, dst_hdr) << 5) + 40u);
  const uint32_t dst_flags = dst_off16 ? (r3 + dst_off16) : 0u;
  uint32_t dst_pos_ea = dst_flags + dst_base_off;
  uint32_t dst_rot_ea = dst_pos_ea + 16u;
  uint32_t dst_scl_ea = dst_pos_ea + 32u;
  uint32_t dst_mask_ea = dst_flags + 16u;

  const uint32_t src_off16 = Ld16(base, r4 + 28u);
  const uint32_t src_hdr = Ld32(base, r4 + 20u);
  const uint32_t src_base_off = Ld32(base, src_hdr - (Ld32(base, src_hdr) << 5) + 40u);
  const uint32_t src_flags = src_off16 ? (r4 + src_off16) : 0u;
  uint32_t src_pos_ea = src_flags + src_base_off;
  uint32_t src_rot_ea = src_pos_ea + 16u;
  uint32_t src_scl_ea = src_pos_ea + 32u;
  uint32_t src_mask_ea = src_flags + 16u;

  ctx.fpscr.enableFlushMode();

  const simde__m128 v_zero = simde_mm_setzero_ps();
  const simde__m128 v_one = simde_mm_set1_ps(1.0f);
  const simde__m128 v_half = simde_mm_set1_ps(0.5f);
  const simde__m128 v_neg1 = simde_mm_set1_ps(-1.0f);
  // Identity quat in LE lane order matching REX_RO_V128(0x822713E0, 0x0, 0x3F800000): lane 0 = 1.0f, lanes 1..3 = 0.
  const simde__m128 v_qid = simde_mm_castsi128_ps(simde_mm_set_epi32(0, 0, 0, 0x3F800000));
  // Sign flip mask for lanes 1..3 (x,y,z in BE): lane 0 = 0, lanes 1..3 = 0x80000000.
  const simde__m128i v_conj = simde_mm_set_epi32(int(0x80000000u), int(0x80000000u), int(0x80000000u), 0);

  auto load_v = [&](uint32_t ea) -> simde__m128 {
    return simde_mm_castsi128_ps(REX_BSWAP128_TWO(simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(ea & ~0xFu))));
  };
  auto store_v = [&](uint32_t ea, simde__m128 v) -> bool {
    const uint32_t a = ea & ~0xFu;
    if (!s.Note(a, 16u)) return false;
    REX_CARD(a);
    simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(a), REX_BSWAP128(simde_mm_castps_si128(v)));
    return true;
  };

  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t m0 = base[dst_mask_ea + 0u] & base[src_mask_ea + 0u];
    const uint8_t m1 = base[dst_mask_ea + 1u] & base[src_mask_ea + 1u];
    const uint8_t m2 = base[dst_mask_ea + 2u] & base[src_mask_ea + 2u];

    const float wp = LdF32(base, w_ea + 0u);
    const float wr = LdF32(base, w_ea + 4u);
    const float ws = LdF32(base, w_ea + 8u);

    // 1. Translation (always write dst_pos to match original store log; skip math if m0 == 0).
    {
      const simde__m128 dp = load_v(dst_pos_ea);
      simde__m128 out_p = dp;
      if (m0 != 0u) {
        const simde__m128 sp_v = load_v(src_pos_ea);
        const simde__m128 v_wp = simde_mm_set1_ps(wp);
        const simde__m128 blended = REX_VMADDFP(sp_v, v_wp, dp);
        const simde__m128i mask = simde_mm_set1_epi8(static_cast<char>(m0));
        out_p = simde_mm_castsi128_ps(simde_mm_or_si128(
            simde_mm_andnot_si128(mask, simde_mm_castps_si128(dp)),
            simde_mm_and_si128(mask, simde_mm_castps_si128(blended))));
      }
      if (!store_v(dst_pos_ea, out_p)) return true;
    }

    // 2. Rotation (skip expensive nlerp + rsqrt + quat mul when m1 == 0!).
    {
      const simde__m128 dr = load_v(dst_rot_ea);
      simde__m128 out_r = dr;
      if (m1 != 0u) {
        const simde__m128 sr = load_v(src_rot_ea);
        const simde__m128 v_wr = simde_mm_set1_ps(wr);
        const simde__m128 neg_mask = simde_mm_cmpgt_ps(v_zero, v_wr);
        const simde__m128 sr_conj = simde_mm_castsi128_ps(simde_mm_xor_si128(simde_mm_castps_si128(sr), v_conj));
        const simde__m128 q_src = simde_mm_castsi128_ps(simde_mm_or_si128(
            simde_mm_andnot_si128(simde_mm_castps_si128(neg_mask), simde_mm_castps_si128(sr)),
            simde_mm_and_si128(simde_mm_castps_si128(neg_mask), simde_mm_castps_si128(sr_conj))));
        const simde__m128 wr_neg = simde_mm_mul_ps(v_wr, v_neg1);
        const simde__m128 w_abs = simde_mm_castsi128_ps(simde_mm_or_si128(
            simde_mm_andnot_si128(simde_mm_castps_si128(neg_mask), simde_mm_castps_si128(v_wr)),
            simde_mm_and_si128(simde_mm_castps_si128(neg_mask), simde_mm_castps_si128(wr_neg))));

        const simde__m128 dot = simde_mm_dp_ps(v_qid, q_src, 0xFF);
        const simde__m128 q_sub = simde_mm_sub_ps(q_src, v_qid);
        const simde__m128 q_add = simde_mm_add_ps(q_src, v_qid);
        const simde__m128 l_pos = REX_VMADDFP(q_sub, w_abs, v_qid);
        const simde__m128 l_neg = REX_VNMSUBFP(q_add, w_abs, v_qid);
        const simde__m128 pos_mask = simde_mm_cmpgt_ps(dot, v_zero);
        const simde__m128 q_lerp = simde_mm_castsi128_ps(simde_mm_or_si128(
            simde_mm_andnot_si128(simde_mm_castps_si128(pos_mask), simde_mm_castps_si128(l_neg)),
            simde_mm_and_si128(simde_mm_castps_si128(pos_mask), simde_mm_castps_si128(l_pos))));

        // Normalize q_lerp with exact PPC vrsqrtefp + 2 Newton-Raphson iterations.
        const simde__m128 len2 = simde_mm_dp_ps(q_lerp, q_lerp, 0xFF);
        simde__m128 rsq = REX_VRSQRTEFP(len2);
        rsq = REX_VMADDFP(simde_mm_mul_ps(rsq, v_half), REX_VNMSUBFP(len2, simde_mm_mul_ps(rsq, rsq), v_one), rsq);
        rsq = REX_VMADDFP(simde_mm_mul_ps(rsq, v_half), REX_VNMSUBFP(len2, simde_mm_mul_ps(rsq, rsq), v_one), rsq);
        const simde__m128 qd = simde_mm_mul_ps(q_lerp, rsq);

        // Exact quaternion product dr * qd (matching lines 242-265 of n_83175DE8.h).
        const simde__m128 dr_yzx = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(dr), 0x9C));
        const simde__m128 dr_w = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(dr), 0x00));
        const simde__m128 qd_yzx = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(qd), 0x9C));
        const simde__m128 qd_w = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(qd), 0x00));
        const simde__m128 xyz_dot = simde_mm_dp_ps(dr, qd, 0xEF);
        const simde__m128 cross_raw = REX_VNMSUBFP(dr_yzx, qd, simde_mm_mul_ps(dr, qd_yzx));
        const simde__m128 cross = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(cross_raw), 0x9C));
        const simde__m128 w_part = simde_mm_sub_ps(simde_mm_mul_ps(dr_w, qd_w), xyz_dot);
        simde__m128 q_prod = REX_VMADDFP(dr, qd_w, REX_VMADDFP(qd, dr_w, cross));
        q_prod = simde_mm_blend_ps(q_prod, simde_mm_permute_ps(w_part, 147), 1);

        const simde__m128i mask = simde_mm_set1_epi8(static_cast<char>(m1));
        out_r = simde_mm_castsi128_ps(simde_mm_or_si128(
            simde_mm_andnot_si128(mask, simde_mm_castps_si128(dr)),
            simde_mm_and_si128(mask, simde_mm_castps_si128(q_prod))));
      }
      if (!store_v(dst_rot_ea, out_r)) return true;
    }

    // 3. Scale (always write dst_scl to match original store log; skip math if m2 == 0).
    {
      const simde__m128 ds = load_v(dst_scl_ea);
      simde__m128 out_s = ds;
      if (m2 != 0u) {
        const simde__m128 ss = load_v(src_scl_ea);
        const simde__m128 v_ws = simde_mm_set1_ps(ws);
        const simde__m128 blended = REX_VMADDFP(ss, v_ws, ds);
        const simde__m128i mask = simde_mm_set1_epi8(static_cast<char>(m2));
        out_s = simde_mm_castsi128_ps(simde_mm_or_si128(
            simde_mm_andnot_si128(mask, simde_mm_castps_si128(ds)),
            simde_mm_and_si128(mask, simde_mm_castps_si128(blended))));
      }
      if (!store_v(dst_scl_ea, out_s)) return true;
    }

    dst_pos_ea += 48u;
    dst_rot_ea += 48u;
    dst_scl_ea += 48u;
    src_pos_ea += 48u;
    src_rot_ea += 48u;
    src_scl_ea += 48u;
    dst_mask_ea += 3u;
    src_mask_ea += 3u;
    w_ea += 12u;
  }
  return true;
}
}  // namespace n_83175DE8

// -----------------------------------------------------------------------------
// 3. sub_8323A5B0 (121 Switch samples, pure 0-call leaf, 0 stack stores)
// zlib inflate_fast(): direct host pointer bit-buffer + memcpy non-overlapping matches
// + single MarkCardsRange at exit instead of per-byte REX_CARD and divwu(len-3, 3).
// -----------------------------------------------------------------------------
namespace n_8323A5B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t z_ea = ctx.r3.u32;
  const uint32_t start = ctx.r4.u32;
  const uint32_t st_ea = Ld32(base, z_ea + 28u);

  const uint32_t in_orig = Ld32(base, z_ea + 0u);
  const uint32_t avail_in = Ld32(base, z_ea + 4u);
  const uint32_t out_orig = Ld32(base, z_ea + 12u);
  const uint32_t avail_out = Ld32(base, z_ea + 16u);

  uint32_t in = in_orig - 1u;
  const uint32_t last = in + avail_in - 5u;
  uint32_t out = out_orig - 1u;
  const uint32_t beg = out - (start - avail_out);
  const uint32_t end = out + avail_out - 257u;

  const uint32_t wsize = Ld32(base, st_ea + 40u);
  const uint32_t whave = Ld32(base, st_ea + 44u);
  const uint32_t wnext = Ld32(base, st_ea + 48u);
  const uint32_t window = Ld32(base, st_ea + 52u);
  uint32_t hold = Ld32(base, st_ea + 56u);
  uint32_t bits = Ld32(base, st_ea + 60u);
  const uint32_t lcode = Ld32(base, st_ea + 76u);
  const uint32_t dcode = Ld32(base, st_ea + 80u);
  const uint32_t lmask = (1u << (Ld32(base, st_ea + 84u) & 0x3Fu)) - 1u;
  const uint32_t dmask = (1u << (Ld32(base, st_ea + 88u) & 0x3Fu)) - 1u;

  const uint8_t* const raw_in = base;
  uint8_t* const raw_out = base;

  // Reserve the maximum possible output write range for Logged guard safety up front?
  // No: Logged compares exact written bytes, so note each write or note out_orig..out_end.
  // We'll note exact output bytes as written via a tiny helper (fast no-op in Fast!).
  auto put_byte = [&](uint8_t b) -> bool {
    ++out;
    if (!s.Note(out, 1u)) return false;
    raw_out[out] = b;
    return true;
  };
  auto copy_bytes = [&](uint32_t from_ea, uint32_t len) -> bool {
    if (!s.Note(out + 1u, len)) return false;
    uint8_t* d = raw_out + out + 1u;
    const uint8_t* src = raw_out + from_ea + 1u;
    if (out + 1u >= from_ea + 1u + len || from_ea + 1u >= out + 1u + len) {
      std::memcpy(d, src, len);
    } else {
      for (uint32_t i = 0; i < len; ++i) d[i] = src[i];
    }
    out += len;
    return true;
  };

  do {
    if (bits < 15u) {
      hold += uint32_t(raw_in[++in]) << bits;
      bits += 8u;
      hold += uint32_t(raw_in[++in]) << bits;
      bits += 8u;
    }
    uint32_t here_ea = lcode + ((hold & lmask) << 2);
    uint8_t op, b;
    uint16_t val;
  dolen:
    op = raw_in[here_ea + 0u];
    b = raw_in[here_ea + 1u];
    hold >>= b;
    bits -= b;
    if (op == 0u) {
      val = Ld16(base, here_ea + 2u);
      if (!put_byte(static_cast<uint8_t>(val))) return true;
    } else if (op & 16u) {
      uint32_t len = Ld16(base, here_ea + 2u);
      op &= 15u;
      if (op) {
        if (bits < op) {
          hold += uint32_t(raw_in[++in]) << bits;
          bits += 8u;
        }
        len += hold & ((1u << op) - 1u);
        hold >>= op;
        bits -= op;
      }
      if (bits < 15u) {
        hold += uint32_t(raw_in[++in]) << bits;
        bits += 8u;
        hold += uint32_t(raw_in[++in]) << bits;
        bits += 8u;
      }
      here_ea = dcode + ((hold & dmask) << 2);
    dodist:
      op = raw_in[here_ea + 0u];
      b = raw_in[here_ea + 1u];
      hold >>= b;
      bits -= b;
      if (op & 16u) {
        uint32_t dist = Ld16(base, here_ea + 2u);
        op &= 15u;
        if (bits < op) {
          hold += uint32_t(raw_in[++in]) << bits;
          bits += 8u;
          if (bits < op) {
            hold += uint32_t(raw_in[++in]) << bits;
            bits += 8u;
          }
        }
        dist += hold & ((1u << op) - 1u);
        hold >>= op;
        bits -= op;
        uint32_t max_d = out - beg;
        if (dist > max_d) {
          uint32_t op_w = dist - max_d;
          if (op_w > whave && static_cast<int32_t>(Ld32(base, st_ea + 7104u)) != 0) {
            if (!St32(base, s, z_ea + 24u, 0x82244970u)) return true;
            if (!St32(base, s, st_ea + 0u, 29u)) return true;
            break;
          }
          uint32_t from = window - 1u;
          if (wnext == 0u) {
            from += wsize - op_w;
            if (op_w < len) {
              len -= op_w;
              if (!copy_bytes(from, op_w)) return true;
              from = out - dist;
            }
          } else if (wnext < op_w) {
            from += wsize + wnext - op_w;
            op_w -= wnext;
            if (op_w < len) {
              len -= op_w;
              if (!copy_bytes(from, op_w)) return true;
              from = window - 1u;
              if (wnext < len) {
                len -= wnext;
                if (!copy_bytes(from, wnext)) return true;
                from = out - dist;
              }
            }
          } else {
            from += wnext - op_w;
            if (op_w < len) {
              len -= op_w;
              if (!copy_bytes(from, op_w)) return true;
              from = out - dist;
            }
          }
          if (len > 0u) {
            if (!copy_bytes(from, len)) return true;
          }
        } else {
          if (!copy_bytes(out - dist, len)) return true;
        }
      } else if ((op & 64u) == 0u) {
        val = Ld16(base, here_ea + 2u);
        here_ea = dcode + ((val + (hold & ((1u << op) - 1u))) << 2);
        goto dodist;
      } else {
        if (!St32(base, s, z_ea + 24u, 0x8221D2F0u)) return true;
        if (!St32(base, s, st_ea + 0u, 29u)) return true;
        break;
      }
    } else if ((op & 64u) == 0u) {
      val = Ld16(base, here_ea + 2u);
      here_ea = lcode + ((val + (hold & ((1u << op) - 1u))) << 2);
      goto dolen;
    } else if (op & 32u) {
      if (!St32(base, s, st_ea + 0u, 11u)) return true;
      break;
    } else {
      if (!St32(base, s, z_ea + 24u, 0x8221D2D4u)) return true;
      if (!St32(base, s, st_ea + 0u, 29u)) return true;
      break;
    }
  } while (in < last && out < end);

  const uint32_t out_written = (out + 1u) - out_orig;
  if (out_written > 0u) MarkCardsRange<S>(base, out_orig, out_written);

  const uint32_t back = bits >> 3;
  in -= back;
  bits -= back << 3;
  hold &= (1u << bits) - 1u;

  if (!St32(base, s, z_ea + 0u, in + 1u)) return true;
  if (!St32(base, s, z_ea + 12u, out + 1u)) return true;
  if (!St32(base, s, z_ea + 4u, (last - in) + 5u)) return true;
  if (!St32(base, s, z_ea + 16u, (end - out) + 257u)) return true;
  if (!St32(base, s, st_ea + 56u, hold)) return true;
  if (!St32(base, s, st_ea + 60u, bits)) return true;
  return true;
}
}  // namespace n_8323A5B0

// -----------------------------------------------------------------------------
// 4. sub_82AC3DD0 (90 Switch samples, pure 0-call leaf)
// Skeleton pose nlerp/lerp (quaternions + translations + scales, count = u16(r3+168)).
// Eliminates per-bone reloads of pointers/count and 30+ PPCVRegister spills per bone.
// -----------------------------------------------------------------------------
namespace n_82AC3DD0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t dst_obj = ctx.r3.u32;
  const uint32_t src_obj = ctx.r4.u32;
  const float wf = static_cast<float>(ctx.f1.f64);
  // Mirror original stack scratch store at r1+36 for guard parity.
  uint32_t wbits;
  std::memcpy(&wbits, &wf, 4);
  if (!St32(base, s, ctx.r1.u32 + 36u, wbits)) return true;

  const uint32_t count = Ld16(base, dst_obj + 168u);
  if (count == 0u) return true;

  ctx.fpscr.enableFlushMode();
  const simde__m128 vw = simde_mm_set1_ps(wf);
  const simde__m128 v_zero = simde_mm_setzero_ps();
  const simde__m128 v_one = simde_mm_set1_ps(1.0f);
  const simde__m128 v_half = simde_mm_set1_ps(0.5f);

  auto load_v = [&](uint32_t ea) -> simde__m128 {
    return simde_mm_castsi128_ps(REX_BSWAP128_TWO(simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(ea & ~0xFu))));
  };

  // Pass 1: Quaternion nlerp (r3+180, r4+180)
  {
    const uint32_t dst_q = Ld32(base, dst_obj + 180u) & ~0xFu;
    const uint32_t src_q = Ld32(base, src_obj + 180u) & ~0xFu;
    if (!s.Note(dst_q, count * 16u)) return true;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t off = i << 4;
      const simde__m128 q0 = load_v(dst_q + off);
      const simde__m128 q1 = load_v(src_q + off);
      const simde__m128 dot = simde_mm_dp_ps(q0, q1, 0xFF);
      const simde__m128 l_pos = REX_VMADDFP(simde_mm_sub_ps(q1, q0), vw, q0);
      const simde__m128 l_neg = REX_VNMSUBFP(simde_mm_add_ps(q1, q0), vw, q0);
      const simde__m128 pos_m = simde_mm_cmpgt_ps(dot, v_zero);
      const simde__m128 ql = simde_mm_castsi128_ps(simde_mm_or_si128(
          simde_mm_andnot_si128(simde_mm_castps_si128(pos_m), simde_mm_castps_si128(l_neg)),
          simde_mm_and_si128(simde_mm_castps_si128(pos_m), simde_mm_castps_si128(l_pos))));
      const simde__m128 len2 = simde_mm_dp_ps(ql, ql, 0xFF);
      simde__m128 rsq = REX_VRSQRTEFP(len2);
      rsq = REX_VMADDFP(simde_mm_mul_ps(rsq, v_half), REX_VNMSUBFP(len2, simde_mm_mul_ps(rsq, rsq), v_one), rsq);
      rsq = REX_VMADDFP(simde_mm_mul_ps(rsq, v_half), REX_VNMSUBFP(len2, simde_mm_mul_ps(rsq, rsq), v_one), rsq);
      const simde__m128 qout = simde_mm_mul_ps(ql, rsq);
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(dst_q + off), REX_BSWAP128(simde_mm_castps_si128(qout)));
    }
    MarkCardsRange<S>(base, dst_q, count * 16u);
  }
  // Pass 2: Translation lerp (r3+184, r4+184)
  {
    const uint32_t dst_p = Ld32(base, dst_obj + 184u) & ~0xFu;
    const uint32_t src_p = Ld32(base, src_obj + 184u) & ~0xFu;
    if (!s.Note(dst_p, count * 16u)) return true;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t off = i << 4;
      const simde__m128 p0 = load_v(dst_p + off);
      const simde__m128 p1 = load_v(src_p + off);
      const simde__m128 pout = REX_VMADDFP(simde_mm_sub_ps(p1, p0), vw, p0);
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(dst_p + off), REX_BSWAP128(simde_mm_castps_si128(pout)));
    }
    MarkCardsRange<S>(base, dst_p, count * 16u);
  }
  // Pass 3: Scale lerp (r3+188, r4+188)
  {
    const uint32_t dst_s = Ld32(base, dst_obj + 188u) & ~0xFu;
    const uint32_t src_s = Ld32(base, src_obj + 188u) & ~0xFu;
    if (!s.Note(dst_s, count * 16u)) return true;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t off = i << 4;
      const simde__m128 s0 = load_v(dst_s + off);
      const simde__m128 s1 = load_v(src_s + off);
      const simde__m128 sout = REX_VMADDFP(simde_mm_sub_ps(s1, s0), vw, s0);
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(dst_s + off), REX_BSWAP128(simde_mm_castps_si128(sout)));
    }
    MarkCardsRange<S>(base, dst_s, count * 16u);
  }
  return true;
}
}  // namespace n_82AC3DD0

// -----------------------------------------------------------------------------
// 5. sub_832BB590 (64 Switch samples, pure 0-call leaf, 0 stack stores)
// Table-driven CRC32 (table at 0x83DF8F90). Direct pointer walk, 0 guest-addr math.
// -----------------------------------------------------------------------------
namespace n_832BB590 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S&) {
  using namespace ncaa_p19;
  const uint32_t buf_ea = ctx.r3.u32;
  const uint32_t len = ctx.r4.u32;
  uint64_t crc = ~ctx.r5.u64;
  if (len != 0u) {
    const uint8_t* p = base + buf_ea;
    const uint32_t tbl_ea = 0x83E18F90u;
    uint32_t c32 = static_cast<uint32_t>(crc);
    for (uint32_t i = 0; i < len; ++i) {
      const uint32_t idx = (c32 ^ p[i]) & 0xFFu;
      c32 = Ld32(base, tbl_ea + (idx << 2)) ^ (c32 >> 8);
    }
    crc = c32;
  }
  ctx.r3.u64 = ~crc;
  return true;
}
}  // namespace n_832BB590

// -----------------------------------------------------------------------------
// 6. sub_82AC3BA8 (56 Switch samples, pure 0-call leaf, 0 stack stores)
// FP16-to-FP32 unpacker (8 half-floats -> 8 big-endian floats per block).
// Eliminates REX_SHUFFLE_TABLE unaligned loads and per-block REX_CARD.
// -----------------------------------------------------------------------------
namespace n_82AC3BA8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t dst_ea = ctx.r3.u32;
  const uint32_t src_ea = ctx.r4.u32;
  const uint32_t count = ctx.r5.u32;
  if (!St32(base, s, dst_ea + 852u, count)) return true;

  const uint32_t blocks = (count + 7u) >> 3;
  if (blocks == 0u) return true;
  const uint32_t dst_aligned = dst_ea & ~0xFu;
  const uint32_t out_bytes = blocks * 32u;
  if (!s.Note(dst_aligned, out_bytes)) return true;

  auto half_to_f32 = [](uint16_t h) -> uint32_t {
    if ((h & 0x7C00u) == 0u) return uint32_t(h & 0x8000u) << 16;
    return (uint32_t(h & 0x8000u) << 16) | (((uint32_t(h & 0x7C00u) + 0x1C000u) << 13)) | (uint32_t(h & 0x03FFu) << 13);
  };

  for (uint32_t b = 0; b < blocks; ++b) {
    const uint32_t s_off = src_ea + (b << 4);
    const uint32_t d_off = dst_aligned + (b << 5);
    // Original PPC loads 8 big-endian u16 from s_off..s_off+14 and writes 8 big-endian f32 to d_off..d_off+28.
    for (uint32_t j = 0; j < 8u; ++j) {
      const uint16_t h = Ld16(base, s_off + (j << 1));
      REX_STORE_D_U32(d_off + (j << 2), 0, half_to_f32(h));
    }
  }
  MarkCardsRange<S>(base, dst_aligned, out_bytes);
  return true;
}
}  // namespace n_82AC3BA8

// -----------------------------------------------------------------------------
// 7. sub_82BB3288 (55 Switch samples, pure 0-call leaf, 0 stack stores)
// 256-sample audio attack/release envelope follower.
// Eliminates 256 per-sample REX_CARD marks and simplifies branch/register traffic.
// -----------------------------------------------------------------------------
namespace n_82BB3288 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t state_ea = ctx.r3.u32 + ((ctx.r9.u32 + 9u) << 2);
  const uint32_t buf_ea = ctx.r4.u32;
  ctx.fpscr.disableFlushMode();
  const double a1 = ctx.f1.f64;
  const double b1 = ctx.f2.f64;
  const double a2 = ctx.f3.f64;
  const double b2 = ctx.f4.f64;
  const uint32_t denorm_bits = 0x219392EFu;
  float denorm_f;
  std::memcpy(&denorm_f, &denorm_bits, 4);
  const double kDenorm = double(denorm_f);

  if (!s.Note(buf_ea, 256u * 4u)) return true;
  double env = double(LdF32(base, state_ea));
  for (uint32_t i = 0; i < 256u; ++i) {
    const uint32_t ea = buf_ea + (i << 2);
    const double x = double(LdF32(base, ea));
    const bool lt = x < env;
    const double c = lt ? a1 : a2;
    const double g = lt ? b1 : b2;
    const double t = REX_FMADDS(g, x, kDenorm);
    env = REX_FNEG_FUSED(REX_FMADDS(c, env, -t));
    const float ef = float(env);
    uint32_t bits;
    std::memcpy(&bits, &ef, 4);
    REX_STORE_D_U32(ea, 0, bits);
  }
  MarkCardsRange<S>(base, buf_ea, 256u * 4u);
  const float ef = float(env);
  uint32_t bits;
  std::memcpy(&bits, &ef, 4);
  if (!St32(base, s, state_ea, bits)) return true;
  return true;
}
}  // namespace n_82BB3288

// -----------------------------------------------------------------------------
// 8. sub_831537D0 (99 Switch samples, pure 0-call leaf, 0 stack stores)
// EA Animation Skeleton Mirror-Swap: swaps mirrored bone vectors with sign flip
// and swaps their validity mask bytes. Hoists constant sign-flip vector and
// fpscr flush mode out of the inner loop.
// -----------------------------------------------------------------------------
namespace n_831537D0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ncaa_p19;
  const uint32_t tbl_ea = ctx.r3.u32;
  const uint32_t mirror_ea = ctx.r4.u32;
  int32_t idx = ctx.r5.s32;
  const uint32_t pose_ea = ctx.r6.u32;
  const uint32_t mask_ea = ctx.r7.u32;

  const uint32_t base_idx0 = Ld32(base, tbl_ea);
  const int16_t cnt16 = static_cast<int16_t>(Ld16(base, tbl_ea + ((uint32_t(idx) - base_idx0) << 5) + 54u));
  const uint32_t cnt = static_cast<uint32_t>(static_cast<int32_t>(cnt16));
  if (cnt == 0u) return true;

  constexpr uint32_t kSignVecEa = 0x83EE1430u;
  const simde__m128 sign_v = simde_mm_castsi128_ps(
      REX_BSWAP128(simde_mm_load_si128(reinterpret_cast<const simde__m128i*>(base + kSignVecEa))));
  bool flushed = false;
  auto ensure_flush = [&]() {
    if (!flushed) {
      ctx.fpscr.enableFlushMode();
      flushed = true;
    }
  };

  auto load_v = [&](uint32_t ea) -> simde__m128 {
    return simde_mm_castsi128_ps(
        REX_BSWAP128(simde_mm_load_si128(reinterpret_cast<const simde__m128i*>(base + ea))));
  };
  auto store_v = [&](uint32_t ea, simde__m128 v) -> bool {
    if (!s.Note(ea, 16u)) return false;
    simde_mm_store_si128(reinterpret_cast<simde__m128i*>(base + ea),
                         REX_BSWAP128(simde_mm_castps_si128(v)));
    REX_CARD(ea);
    return true;
  };

  uint32_t mptr_ea = mirror_ea + (uint32_t(idx) << 2);
  for (uint32_t iter = 0; iter < cnt; ++iter, ++idx, mptr_ea += 4u) {
    const int32_t m = static_cast<int32_t>(Ld32(base, mptr_ea));
    if (m > idx) {
      const uint8_t vi = base[uint32_t(idx) + mask_ea];
      const uint8_t vm = base[uint32_t(m) + mask_ea];
      if (vi == 0u && vm == 0u) continue;

      const uint32_t bidx = Ld32(base, tbl_ea);
      const uint32_t off_m = Ld32(base, tbl_ea + ((uint32_t(m) - bidx) << 5) + 40u);
      const uint32_t off_i = Ld32(base, tbl_ea + ((uint32_t(idx) - bidx) << 5) + 40u);
      const uint16_t hdr_off = Ld16(base, pose_ea + 28u);
      const uint32_t pbase = hdr_off ? (pose_ea + uint32_t(hdr_off)) : 0u;
      const uint32_t ea_m = (pbase + off_m) & ~0xFu;
      const uint32_t ea_i = (pbase + off_i) & ~0xFu;

      ensure_flush();
      const simde__m128 qm = simde_mm_mul_ps(load_v(ea_m), sign_v);
      const simde__m128 qi = simde_mm_mul_ps(load_v(ea_i), sign_v);
      if (!store_v(ea_i, qm)) return true;
      if (!store_v(ea_m, qi)) return true;
      if (!St8(base, s, uint32_t(idx) + mask_ea, vm)) return true;
      if (!St8(base, s, uint32_t(m) + mask_ea, vi)) return true;
    } else if (m == idx) {
      const uint8_t vi = base[uint32_t(idx) + mask_ea];
      if (vi == 0u) continue;

      const uint32_t bidx = Ld32(base, tbl_ea);
      const uint32_t off_i = Ld32(base, tbl_ea + ((uint32_t(idx) - bidx) << 5) + 40u);
      const uint16_t hdr_off = Ld16(base, pose_ea + 28u);
      const uint32_t pbase = hdr_off ? (pose_ea + uint32_t(hdr_off)) : 0u;
      const uint32_t ea_i = (pbase + off_i) & ~0xFu;

      ensure_flush();
      const simde__m128 qi = simde_mm_mul_ps(load_v(ea_i), sign_v);
      if (!store_v(ea_i, qi)) return true;
    }
  }
  return true;
}
}  // namespace n_831537D0
