// NCAA 2014-nx (2026-12-20): hand-written natives of the skeletal animation math on the draw-submitting game thread.
//
// Where the time is: the copy of sub_82AF69B0 (2.6 % of the thread's samples, LOGS 12172026-195521) and the console
// profile of 2026-12-12 before copies existed (app/src/cpu/hot/localized_bulk.txt, samples per function): sub_82A8BE70
// 420, sub_82A96E80 215, sub_8248C830 76, sub_8245B8B0 66, sub_82A84050 9. One pose per skeleton: per bone a local
// matrix from a quaternion, a scale and a translation (sub_82A84050), times its parent's matrix, then up to two constraint
// matrices (sub_8248C830); then a skinning palette, each bone's matrix times its rest matrix, three rows per bone
// (sub_82A96E80 / sub_8245B8B0).
//
// What the natives leave out: the recompiled functions pass every matrix through their own stack frames (the local
// matrix stored by sub_82A84050 and read back, the bone's product stored for sub_8248C830 and read back, the palette's
// two matrices copied to the frame and read back), each store and load byte-swapped. Here the matrices stay in
// registers; only what the originals leave in memory above the caller's r1 is written, in the same order (a parent or
// constraint matrix that is itself an earlier bone's output is read after that output is stored and before this bone's
// is, as in the original). Every float operation is the generated code's own (the same macros, operands in the same
// order), so the results are bit for bit the recompiled ones.
//
// Guest addresses may be named in this folder only (see banjo_hand_natives.h).
#pragma once

namespace ncaa_anim {

using VI = simde__m128i;
using VF = simde__m128;

[[gnu::always_inline]] inline VI Load(uint8_t* base, uint32_t ea) {
  ea &= ~0xFu;
  return REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(ea)));
}
template <class S>
[[gnu::always_inline]] inline bool Store(uint8_t* base, S& s, uint32_t ea, VI v) {
  ea &= ~0xFu;
  if (!s.Note(ea, 16u)) return false;
  REX_CARD(ea), simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea), REX_BSWAP128(v));
  return true;
}
[[gnu::always_inline]] inline VF F(VI v) { return simde_mm_castsi128_ps(v); }
[[gnu::always_inline]] inline VI I(VF v) { return simde_mm_castps_si128(v); }

// One row of m * n as the game's vmulfp128 / vmaddfp chains write it (sub_82A8BE70, sub_82A8C2E8, sub_8248C830): the
// splat of m's x times n0, then + y * n1, + z * n2, + w * n3, the splat the first operand of every product.
[[gnu::always_inline]] inline VI Row(VI m, const VI* n) {
  VF a = simde_mm_mul_ps(F(simde_mm_shuffle_epi32(m, 0xFF)), F(n[0]));
  a = REX_VMADDFP(F(simde_mm_shuffle_epi32(m, 0xAA)), F(n[1]), a);
  a = REX_VMADDFP(F(simde_mm_shuffle_epi32(m, 0x55)), F(n[2]), a);
  a = REX_VMADDFP(F(simde_mm_shuffle_epi32(m, 0x00)), F(n[3]), a);
  return I(a);
}
[[gnu::always_inline]] inline void Times(const VI* m, const VI* n, VI* out) {
  const VI r0 = Row(m[0], n), r1 = Row(m[1], n), r2 = Row(m[2], n), r3 = Row(m[3], n);
  out[0] = r0, out[1] = r1, out[2] = r2, out[3] = r3;
}

// sub_82A84050: the local matrix of a bone from v1 (scale), v2, v3 (rotation quaternion) and v4 (translation). The
// generated statements one for one; its four stores to r3 that it reads back are the values themselves (r3 + 16, + 32,
// + 48 are reloaded after being stored and before being stored again), and the four rows it leaves at r3 are `row`.
[[gnu::always_inline]] inline void Build(const PPCVRegister& in1, const PPCVRegister& in2, const PPCVRegister& in3,
                                         const PPCVRegister& in4, VI* row) {
  PPCVRegister l_v0, l_v1 = in1, l_v2 = in2, l_v3 = in3, l_v4 = in4, l_v5, l_v6, l_v7, l_v8, l_v9, l_v10, l_v11, l_v12,
      l_v13;
  PPCVRegister v32, v33, v34, v35, v36, v37, v38, v39, v40, v41, v42, v43, v44, v45, v46, v47, v48, v49, v50, v51, v52,
      v53, v54, v55, v56, v57, v58, v59, v60, v61, v62, v63, vTemp;
  PPCRegister temp;
  simde_mm_store_ps(v63.f32, simde_mm_add_ps(simde_mm_load_ps(l_v3.f32), simde_mm_load_ps(l_v3.f32)));
  simde_mm_store_si128((simde__m128i*)v62.u32, simde_mm_set1_epi32(int(0x0)));
  simde_mm_store_si128((simde__m128i*)v61.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)l_v3.u32), 0xF8));
  simde_mm_store_si128((simde__m128i*)v60.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)l_v3.u32), 0x0));
  REX_VUPKD3D_SHORT2(vTemp, temp, v62);
  v59 = vTemp;
  simde_mm_store_si128((simde__m128i*)v57.u8, simde_mm_load_si128((simde__m128i*)v62.u8));
  simde_mm_store_si128((simde__m128i*)v58.u8, simde_mm_load_si128((simde__m128i*)v62.u8));
  simde_mm_store_si128((simde__m128i*)v56.u8, simde_mm_load_si128((simde__m128i*)v62.u8));
  simde_mm_store_si128((simde__m128i*)v55.u8, simde_mm_load_si128((simde__m128i*)v62.u8));
  simde_mm_store_si128((simde__m128i*)v54.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v59.u32), 0x1));
  simde_mm_store_ps(v57.f32, simde_mm_blend_ps(simde_mm_load_ps(v57.f32), simde_mm_permute_ps(simde_mm_load_ps(l_v1.f32), 228), 8));
  simde_mm_store_ps(v58.f32, simde_mm_blend_ps(simde_mm_load_ps(v58.f32), simde_mm_permute_ps(simde_mm_load_ps(l_v1.f32), 228), 4));
  simde_mm_store_si128((simde__m128i*)v53.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v59.u32), 0x54));
  simde_mm_store_ps(v56.f32, simde_mm_blend_ps(simde_mm_load_ps(v56.f32), simde_mm_permute_ps(simde_mm_load_ps(l_v1.f32), 228), 2));
  simde_mm_store_si128((simde__m128i*)l_v13.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v59.u32), 0x54));
  simde_mm_store_ps(v55.f32, simde_mm_blend_ps(simde_mm_load_ps(v55.f32), simde_mm_permute_ps(simde_mm_load_ps(l_v2.f32), 228), 14));
  simde_mm_store_ps(v52.f32, simde_mm_mul_ps(simde_mm_load_ps(l_v3.f32), simde_mm_load_ps(v63.f32)));
  simde_mm_store_si128((simde__m128i*)v51.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v63.u32), 0x64));
  simde_mm_store_si128((simde__m128i*)v50.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v63.u32), 0x9C));
  simde_mm_store_si128((simde__m128i*)v46.u8, simde_mm_load_si128((simde__m128i*)v57.u8));
  // stvx v58 -> r3 + 16, then lvx v47 <- r3 + 16
  v47 = v58;
  simde_mm_store_ps(v62.f32, simde_mm_blend_ps(simde_mm_load_ps(v62.f32), simde_mm_permute_ps(simde_mm_load_ps(l_v4.f32), 228), 14));
  simde_mm_store_si128((simde__m128i*)v40.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v47.u32), 0xFF));
  simde_mm_store_si128((simde__m128i*)v44.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v52.u32), 0xBF));
  simde_mm_store_ps(v49.f32, simde_mm_mul_ps(simde_mm_load_ps(v61.f32), simde_mm_load_ps(v51.f32)));
  simde_mm_store_ps(v48.f32, simde_mm_mul_ps(simde_mm_load_ps(v60.f32), simde_mm_load_ps(v50.f32)));
  simde_mm_store_si128((simde__m128i*)v42.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v52.u32), 0x5B));
  simde_mm_store_si128((simde__m128i*)v45.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v46.u32), 0xFF));
  // stvx v56 -> r3 + 32, then lvx v39 <- r3 + 32
  simde_mm_store_si128((simde__m128i*)l_v11.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v46.u32), 0xAA));
  v39 = v56;
  simde_mm_store_ps(v38.f32, simde_mm_sub_ps(simde_mm_load_ps(v54.f32), simde_mm_load_ps(v44.f32)));
  simde_mm_store_si128((simde__m128i*)l_v7.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v46.u32), 0x55));
  simde_mm_store_si128((simde__m128i*)l_v9.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v47.u32), 0xAA));
  simde_mm_store_ps(v37.f32, simde_mm_sub_ps(simde_mm_load_ps(v53.f32), simde_mm_load_ps(v55.f32)));
  simde_mm_store_si128((simde__m128i*)l_v5.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v46.u32), 0x0));
  // stvx v57 -> r3 (stored again below)
  simde_mm_store_si128((simde__m128i*)l_v6.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v47.u32), 0x55));
  simde_mm_store_si128((simde__m128i*)l_v3.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v47.u32), 0x0));
  simde_mm_store_ps(v43.f32, simde_mm_add_ps(simde_mm_load_ps(v49.f32), simde_mm_load_ps(v48.f32)));
  simde_mm_store_ps(v41.f32, simde_mm_sub_ps(simde_mm_load_ps(v49.f32), simde_mm_load_ps(v48.f32)));
  simde_mm_store_ps(v34.f32, simde_mm_sub_ps(simde_mm_load_ps(v38.f32), simde_mm_load_ps(v42.f32)));
  // stvx v37 -> r3 + 48, then lvx v33 <- r3 + 48
  v33 = v37;
  simde_mm_store_si128((simde__m128i*)v32.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v33.u32), 0xFF));
  simde_mm_store_ps(v34.f32, simde_mm_blend_ps(simde_mm_load_ps(v34.f32), simde_mm_permute_ps(simde_mm_load_ps(v59.f32), 57), 1));
  simde_mm_store_si128((simde__m128i*)v36.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v43.u32), 0xBD));
  simde_mm_store_si128((simde__m128i*)v35.u8, simde_mm_alignr_epi8(simde_mm_load_si128((simde__m128i*)v41.u8), simde_mm_load_si128((simde__m128i*)v43.u8), 8));
  simde_mm_store_si128((simde__m128i*)l_v2.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v33.u32), 0xAA));
  simde_mm_store_si128((simde__m128i*)v63.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v39.u32), 0xFF));
  simde_mm_store_ps(v36.f32, simde_mm_blend_ps(simde_mm_load_ps(v36.f32), simde_mm_permute_ps(simde_mm_load_ps(v41.f32), 57), 6));
  simde_mm_store_si128((simde__m128i*)v60.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v34.u32), 0xF8));
  simde_mm_store_si128((simde__m128i*)v61.u8, simde_mm_load_si128((simde__m128i*)v34.u8));
  simde_mm_store_si128((simde__m128i*)l_v0.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v35.u32), 0x77));
  simde_mm_store_si128((simde__m128i*)l_v12.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)v60.u32), simde_mm_load_si128((simde__m128i*)v36.u32)));
  simde_mm_store_ps(v61.f32, simde_mm_blend_ps(simde_mm_load_ps(v61.f32), simde_mm_permute_ps(simde_mm_load_ps(v36.f32), 57), 6));
  simde_mm_store_ps(l_v0.f32, simde_mm_blend_ps(simde_mm_load_ps(l_v0.f32), simde_mm_permute_ps(simde_mm_load_ps(v34.f32), 228), 3));
  simde_mm_store_ps(l_v10.f32, simde_mm_mul_ps(simde_mm_load_ps(v45.f32), simde_mm_load_ps(v61.f32)));
  simde_mm_store_ps(l_v8.f32, simde_mm_mul_ps(simde_mm_load_ps(v40.f32), simde_mm_load_ps(v61.f32)));
  simde_mm_store_ps(l_v11.f32, REX_VMADDFP(simde_mm_load_ps(l_v11.f32), simde_mm_load_ps(l_v12.f32), simde_mm_load_ps(l_v10.f32)));
  simde_mm_store_ps(l_v10.f32, REX_VMADDFP(simde_mm_load_ps(l_v9.f32), simde_mm_load_ps(l_v12.f32), simde_mm_load_ps(l_v8.f32)));
  simde_mm_store_si128((simde__m128i*)l_v9.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v39.u32), 0xAA));
  simde_mm_store_ps(l_v8.f32, simde_mm_mul_ps(simde_mm_load_ps(v63.f32), simde_mm_load_ps(v61.f32)));
  simde_mm_store_ps(l_v11.f32, REX_VMADDFP(simde_mm_load_ps(l_v7.f32), simde_mm_load_ps(l_v0.f32), simde_mm_load_ps(l_v11.f32)));
  simde_mm_store_si128((simde__m128i*)l_v7.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v33.u32), 0x55));
  simde_mm_store_ps(l_v10.f32, REX_VMADDFP(simde_mm_load_ps(l_v6.f32), simde_mm_load_ps(l_v0.f32), simde_mm_load_ps(l_v10.f32)));
  simde_mm_store_si128((simde__m128i*)l_v6.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v39.u32), 0x55));
  simde_mm_store_ps(l_v11.f32, REX_VMADDFP(simde_mm_load_ps(l_v5.f32), simde_mm_load_ps(l_v13.f32), simde_mm_load_ps(l_v11.f32)));
  simde_mm_store_si128((simde__m128i*)l_v5.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v33.u32), 0x0));
  simde_mm_store_ps(l_v10.f32, REX_VMADDFP(simde_mm_load_ps(l_v3.f32), simde_mm_load_ps(l_v13.f32), simde_mm_load_ps(l_v10.f32)));
  row[0] = simde_mm_load_si128((simde__m128i*)l_v11.u8);  // stvx v11 -> r3
  simde_mm_store_ps(l_v11.f32, simde_mm_mul_ps(simde_mm_load_ps(v32.f32), simde_mm_load_ps(v61.f32)));
  row[1] = simde_mm_load_si128((simde__m128i*)l_v10.u8);  // stvx v10 -> r3 + 16
  simde_mm_store_ps(l_v11.f32, REX_VMADDFP(simde_mm_load_ps(l_v2.f32), simde_mm_load_ps(l_v12.f32), simde_mm_load_ps(l_v11.f32)));
  simde_mm_store_ps(l_v12.f32, REX_VMADDFP(simde_mm_load_ps(l_v9.f32), simde_mm_load_ps(l_v12.f32), simde_mm_load_ps(l_v8.f32)));
  simde_mm_store_si128((simde__m128i*)l_v10.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v39.u32), 0x0));
  simde_mm_store_ps(l_v11.f32, REX_VMADDFP(simde_mm_load_ps(l_v7.f32), simde_mm_load_ps(l_v0.f32), simde_mm_load_ps(l_v11.f32)));
  simde_mm_store_ps(l_v0.f32, REX_VMADDFP(simde_mm_load_ps(l_v6.f32), simde_mm_load_ps(l_v0.f32), simde_mm_load_ps(l_v12.f32)));
  simde_mm_store_ps(l_v12.f32, REX_VMADDFP(simde_mm_load_ps(l_v5.f32), simde_mm_load_ps(l_v13.f32), simde_mm_load_ps(l_v11.f32)));
  simde_mm_store_ps(l_v0.f32, REX_VMADDFP(simde_mm_load_ps(l_v10.f32), simde_mm_load_ps(l_v13.f32), simde_mm_load_ps(l_v0.f32)));
  simde_mm_store_ps(v59.f32, simde_mm_add_ps(simde_mm_load_ps(l_v12.f32), simde_mm_load_ps(v55.f32)));
  row[2] = simde_mm_load_si128((simde__m128i*)l_v0.u8);  // stvx v0 -> r3 + 32
  simde_mm_store_ps(v58.f32, simde_mm_add_ps(simde_mm_load_ps(v59.f32), simde_mm_load_ps(v62.f32)));
  row[3] = simde_mm_load_si128((simde__m128i*)v58.u8);  // stvx v58 -> r3 + 48
}

// sub_8248C830's two constraint steps on the matrix m (in registers): for j = 0, 1 the byte at table + 2 * bone + j,
// unless 255, names a 64-byte matrix c of the array at 4(owner); m becomes c * m. Returns how many steps were taken.
// `each` runs after every step (the standalone native stores there, as the original does).
template <class Each>
[[gnu::always_inline]] inline bool Constrain(uint8_t* base, uint32_t owner, uint32_t bone, VI* m, Each&& each) {
  const uint32_t table = REX_LOAD_D_U32(owner, 20) + (bone << 1), mats = REX_LOAD_D_U32(owner, 4);
  for (uint32_t j = 0; j < 2; ++j) {
    const uint32_t c = REX_LOAD_U8(table + j);
    if (c == 255u) continue;
    const uint32_t at = (c << 6) + mats;
    VI cm[4];
    for (uint32_t k = 0; k < 4; ++k) cm[k] = Load(base, at + 16u * k);
    Times(cm, m, m);
    if (!each()) return false;
  }
  return true;
}

[[gnu::always_inline]] inline void TransposeRest(const VI* b, VI* col) {
  const VI m02 = simde_mm_unpackhi_epi32(b[2], b[0]), m13 = simde_mm_unpackhi_epi32(b[3], b[1]);
  const VI l02 = simde_mm_unpacklo_epi32(b[2], b[0]), l13 = simde_mm_unpacklo_epi32(b[3], b[1]);
  col[0] = simde_mm_unpackhi_epi32(m13, m02);
  col[1] = simde_mm_unpacklo_epi32(m13, m02);
  col[2] = simde_mm_unpackhi_epi32(l13, l02);
}

// The palette kernel of sub_82A96E80 and sub_8245B8B0: the transposed first three columns of rest (b) against the four
// rows of the bone's matrix (a): three rows, each REX_DP_QUAD of the four dot products as the generated code merges them.
[[gnu::always_inline]] inline void Palette(const VI* a, const VI* col, VI* out) {
  for (int j = 0; j < 3; ++j) {
    const VF c = F(col[j]);
    const VF d0 = REX_DP_PROD(F(a[0]), c, 0xFF), d1 = REX_DP_PROD(F(a[1]), c, 0xFF);
    const VF d2 = REX_DP_PROD(F(a[2]), c, 0xFF), d3 = REX_DP_PROD(F(a[3]), c, 0xFF);
    out[j] = I(REX_DP_QUAD(d3, d2, d1, d0));
  }
}

// Both palette functions: obj = r3 (its rest matrices at obj + 64, 64 bytes each), d = 16384(obj); the bone matrices
// at 40(d), the bone list (bytes) at 72(d), its length at 16392(obj); out (r4) + 48 per entry of three rows. With a
// remap (sub_82A96E80, r5 != 0): the byte remap[bone] (40(r5)), when not zero, names the matrix of 8(r5) used instead.
// The frame (2026-12-20, after the PC guard): sub_82A96E80 leaves its back chain (sp - 336) and, with a remap, the last
// entry's two matrices as it copied them raw to its frame (frame + 80: the bone's, + 144: the remap's, the latter read
// even when the remap byte is 0); sub_8245B8B0 writes no frame. `chain` = 0: no frame (sub_8245B8B0 itself).
template <class S>
[[gnu::always_inline]] inline bool PaletteLoop(PPCContext& ctx, uint8_t* base, S& s, uint32_t remap_owner,
                                               bool chain) {
  const uint32_t sp = ctx.r1.u32, frame = sp - 336u;
  if (chain) REX_CHAIN_STORE(BANJO_HOT_STORE_D_U32(sp, -336, sp));
  if (s.Stopped()) return true;
  const uint32_t obj = ctx.r3.u32, d = REX_LOAD_D_U32(obj, 16384), n = REX_LOAD_D_U32(obj, 16392);
  const uint32_t mats = REX_LOAD_D_U32(d, 40), list = REX_LOAD_D_U32(d, 72);
  const uint32_t rest = obj + 64u;
  if (n == 0) return true;
  const uint32_t remap = remap_owner ? REX_LOAD_D_U32(remap_owner, 40) : 0, alt = remap_owner ? REX_LOAD_D_U32(remap_owner, 8) : 0;
  const uint32_t count = (n - 1u) / 3u + 1u;
  s.Hand(remap_owner ? ::banjo::hand::kNcaaPaletteRemap : ::banjo::hand::kNcaaPalette, count);
  ctx.fpscr.enableFlushMode();
  uint32_t out = ctx.r4.u32 + 32u;
  VI raw_a[4], raw_b[4];  // the last entry's frame copies (guest byte order)
  for (uint32_t e = 0; e < count; ++e) {
    const uint32_t bone = REX_LOAD_U8(list + e), off = bone << 6;  // lbzu from list - 1
    VI a[4], b[4], rows[3];
    uint32_t src = mats + off;
    if (remap_owner) {
      const uint32_t r = REX_LOAD_U8(bone + remap), at = (r << 6) + alt;
      // Only the final pair of raw matrices survives in the guest frame.
      // Snapshot before output (it may alias the source), even for remap zero.
      if (e + 1u == count) {
        for (uint32_t k = 0; k < 4; ++k) {
          raw_a[k] = simde_mm_load_si128((const VI*)REX_RAW_ADDR((src + 16u * k) & ~0xFu));
          raw_b[k] = simde_mm_load_si128((const VI*)REX_RAW_ADDR((at + 16u * k) & ~0xFu));
          a[k] = REX_BSWAP128(r ? raw_b[k] : raw_a[k]);
        }
      } else {
        if (r) src = at;
        for (uint32_t k = 0; k < 4; ++k) a[k] = Load(base, src + 16u * k);
      }
    } else {
      for (uint32_t k = 0; k < 4; ++k) a[k] = Load(base, src + 16u * k);
    }
    const uint32_t addr = (rest + off) & ~15u;
#if defined(__aarch64__) && defined(__SWITCH__)
    // LD4 deinterleaves the four big-endian rows. Reverse each entire
    // column to get the VMX lane order, leaving the dot product unchanged.
    VI col[3];
    if (addr <= 0xffffffc0u) {
      const auto cols = vld4q_u32(reinterpret_cast<const uint32_t*>(REX_RAW_ADDR(addr)));
      for (int k = 0; k < 3; ++k)
        col[k] = REX_BSWAP128(simde_mm_loadu_si128(reinterpret_cast<const VI*>(&cols.val[k])));
    } else {
      // Guest address wrap: translate each row separately.
      for (int k = 0; k < 4; ++k) b[k] = Load(base, addr + 16u * k);
      TransposeRest(b, col);
    }
#else
    VI col[3];
    for (int k = 0; k < 4; ++k) b[k] = Load(base, addr + 16u * k);
    TransposeRest(b, col);
#endif
    Palette(a, col, rows);
    if (!Store(base, s, out - 32u, rows[0]) || !Store(base, s, out - 16u, rows[1]) || !Store(base, s, out, rows[2]))
      return true;
    out += 48u;
  }
  if (remap_owner) {
    for (uint32_t k = 0; k < 4; ++k) {
      const uint32_t ea = (frame + 80u + 16u * k) & ~0xFu, eb = (frame + 144u + 16u * k) & ~0xFu;
      if (!s.Note(ea, 16u)) return true;
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea), raw_a[k]);
      if (!s.Note(eb, 16u)) return true;
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(eb), raw_b[k]);
    }
  }
  return true;
}

}  // namespace ncaa_anim

// sub_82A84050 by itself (the other pose loops call it: sub_82A8C0B8, sub_82A8C2E8, sub_82A8C478): its four rows to r3.
namespace n_82A84050 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kNcaaBoneLocal)) [[unlikely]] return false;
  s.Hand(kNcaaBoneLocal, 1);
  ctx.fpscr.enableFlushMode();
  ncaa_anim::VI row[4];
  ncaa_anim::Build(ctx.v1, ctx.v2, ctx.v3, ctx.v4, row);
  const uint32_t r3 = ctx.r3.u32;
  // The original's last four stores, in its order: r3 + 16 was stored before r3 + 0 in its last pair; the final
  // values are what matters (each address is written by its last store), and nothing is read in between.
  for (uint32_t k = 0; k < 4; ++k)
    if (!ncaa_anim::Store(base, s, r3 + 16u * k, row[k])) return true;
  return true;
}
}  // namespace n_82A84050

// sub_8248C830 by itself: the constraint steps on the matrix at r3 (r4 owner, r5 bone); stored after each step, as the
// original does (a constraint matrix could be the one at r3).
namespace n_8248C830 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kNcaaConstraint)) [[unlikely]] return false;
  s.Hand(kNcaaConstraint, 1);
  ctx.fpscr.enableFlushMode();
  const uint32_t r3 = ctx.r3.u32;
  ncaa_anim::VI m[4];
  for (uint32_t k = 0; k < 4; ++k) m[k] = ncaa_anim::Load(base, r3 + 16u * k);
  ncaa_anim::Constrain(base, ctx.r4.u32, ctx.r5.u32, m, [&] {
    for (uint32_t k = 0; k < 4; ++k)
      if (!ncaa_anim::Store(base, s, r3 + 16u * k, m[k])) return false;
    return true;
  });
  return true;
}
}  // namespace n_8248C830

// sub_82A8BE70: the pose of a skeleton with constraints. obj = r3, d = 16384(obj), bones = 16388(obj) (signed; none
// when <= 0). Per bone i: b = byte 56(d)[i]; the local matrix as sub_82A84050 builds it from v1 = r4[b], v2 = 0,
// v3 = r5[b], v4 = r6[b] + 24(d)[i] (16-byte entries); times the parent's matrix (obj + 64, 64 bytes
// per bone, parent = i + the signed halfword 104(d)[i]); then sub_8248C830's constraints (owner r7); stored at
// obj + 64 + 64 * i. The original's prefetches (dcbt) are left out; it stores r3 at 20 of the caller's frame.
namespace n_82A8BE70 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kNcaaPose)) [[unlikely]] return false;
  const uint32_t obj = ctx.r3.u32, sp = ctx.r1.u32, frame = sp - 400u;
  // The original's frame (2026-12-20, after the PC guard): v127 saved at sp - 176, the back chain, r3 at 20 of the
  // caller's frame; at the end the last bone's product (frame + 96, as constrained) and local matrix (frame + 160).
  {
    const uint32_t ea = (sp - 176u) & ~0xFu;
    if (!s.Note(ea, 16u)) return true;
    simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea), REX_BSWAP128(simde_mm_load_si128((simde__m128i*)ctx.v127.u8)));
  }
  REX_CHAIN_STORE(BANJO_HOT_STORE_D_U32(sp, -400, sp));
  BANJO_HOT_STORE_D_U32(sp, 20, obj);
  if (s.Stopped()) return true;
  const int32_t bones = int32_t(REX_LOAD_D_U32(obj, 16388));
  if (bones <= 0) return true;
  s.Hand(kNcaaPose, uint32_t(bones));
  const uint32_t d = REX_LOAD_D_U32(obj, 16384), parents = REX_LOAD_D_U32(d, 104), slots = REX_LOAD_D_U32(d, 56);
  const uint32_t r4 = ctx.r4.u32, r5 = ctx.r5.u32, r6 = ctx.r6.u32, owner = ctx.r7.u32, out = obj + 64u;
  uint32_t trans = REX_LOAD_D_U32(d, 24);
  ctx.fpscr.enableFlushMode();
  PPCVRegister v1, v2, v3, v4;
  simde_mm_store_si128((simde__m128i*)v2.u8, simde_mm_setzero_si128());
  // A chain frequently consumes the matrix just stored. Keep its exact
  // VMX bits across iterations. All guest stores and card marks still run.
  ncaa_anim::VI previous[4]{};
  for (uint32_t i = 0; i < uint32_t(bones); ++i, trans += 16u) {
    const uint32_t o = uint32_t(REX_LOAD_U8(slots + i)) << 4;
    const ncaa_anim::VI t = ncaa_anim::Load(base, trans), p = ncaa_anim::Load(base, o + r6);
    simde_mm_store_si128((simde__m128i*)v3.u8, ncaa_anim::Load(base, o + r5));
    simde_mm_store_ps(v4.f32, simde_mm_add_ps(ncaa_anim::F(p), ncaa_anim::F(t)));
    simde_mm_store_si128((simde__m128i*)v1.u8, ncaa_anim::Load(base, o + r4));
    ncaa_anim::VI local[4], parent[4], m[4];
    ncaa_anim::Build(v1, v2, v3, v4, local);
    const int32_t rel = int16_t(REX_LOAD_U16(parents + 2u * i));
    const uint32_t at = (uint32_t(rel + int32_t(i)) << 6) + out;
    if (i && rel == -1) {
      for (uint32_t k = 0; k < 4; ++k) parent[k] = previous[k];
    } else {
      for (uint32_t k = 0; k < 4; ++k) parent[k] = ncaa_anim::Load(base, at + 16u * k);
    }
    ncaa_anim::Times(local, parent, m);
    ncaa_anim::Constrain(base, owner, i, m, [] { return true; });
    for (uint32_t k = 0; k < 4; ++k)
      if (!ncaa_anim::Store(base, s, out + 64u * i + 16u * k, m[k])) return true;
    for (uint32_t k = 0; k < 4; ++k) previous[k] = m[k];
    if (i + 1u == uint32_t(bones)) {
      for (uint32_t k = 0; k < 4; ++k)
        if (!ncaa_anim::Store(base, s, frame + 96u + 16u * k, m[k]) ||
            !ncaa_anim::Store(base, s, frame + 160u + 16u * k, local[k]))
          return true;
    }
  }
  return true;
}
}  // namespace n_82A8BE70

// sub_82A96E80 (remap in r5; none: it is sub_8245B8B0) and sub_8245B8B0: the skinning palette.
namespace n_82A96E80 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kNcaaPaletteRemap)) [[unlikely]] return false;
  return ncaa_anim::PaletteLoop(ctx, base, s, ctx.r5.u32, true);
}
}  // namespace n_82A96E80
namespace n_8245B8B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kNcaaPalette)) [[unlikely]] return false;
  return ncaa_anim::PaletteLoop(ctx, base, s, 0u, false);
}
}  // namespace n_8245B8B0

// ---- The per-object draw record of sub_82DE98E8 (1.6 % of the draw-submitting thread, LOGS 12172026-195521) ----
// For each object it builds a 132-byte record in its own frame: sub_82DD69F0 fills it (85 samples in the console profile
// of 2026-12-12, the most of that copy), sub_82DE5CC8 copies the object's fields over it. The recompiled functions store
// one 4-byte word at a time, each byte-swapped, noted and card-checked; here a record is a few 16-byte stores of the
// same bytes. The float words go through rex::ppc::QuietSingleBits as the generated stfs does (lfs then stfs).
namespace ncaa_rec {
// n big-endian words at ea (host values in w): one note, one copy, the cards of the first and the last byte.
template <class S>
[[gnu::always_inline]] inline bool Words(uint8_t* base, S& s, uint32_t ea, const uint32_t* w, uint32_t n) {
  if (!s.Note(ea, 4u * n)) return false;
  uint32_t be[16];
  for (uint32_t k = 0; k < n; ++k) be[k] = __builtin_bswap32(w[k]);
  std::memcpy(REX_RAW_ADDR(ea), be, 4u * n);
  REX_CARD(ea);
  REX_CARD(ea + 4u * n - 1u);
  return true;
}
}  // namespace ncaa_rec

// sub_82DD69F0: the record's defaults. Words 0-15, 17-20, 22-25 the float at 0x82000B00 (0.0); 16 and 21 two pointers
// into the image; 29-32 zero; 26-28 not written.
namespace n_82DD69F0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kNcaaRecordInit)) [[unlikely]] return false;
  s.Hand(kNcaaRecordInit, 1);
  const uint32_t p = ctx.r3.u32;
  const uint32_t f = rex::ppc::QuietSingleBits(REX_RO_CFG_U32(0x82000B00, 0x0u, REX_LOAD_D_U32(0x82000000u, 2816)));
  constexpr uint32_t kA = 0x820DEB30u, kB = 0x820DEB34u;
  const uint32_t w0[16] = {f, f, f, f, f, f, f, f, f, f, f, f, f, f, f, f};
  const uint32_t w1[10] = {kA, f, f, f, f, kB, f, f, f, f};
  const uint32_t w2[4] = {0, 0, 0, 0};
  if (!ncaa_rec::Words(base, s, p, w0, 16) || !ncaa_rec::Words(base, s, p + 64u, w1, 10) ||
      !ncaa_rec::Words(base, s, p + 116u, w2, 4))
    return true;
  return true;
}
}  // namespace n_82DD69F0

// sub_82DE5CC8: r3 <- the object at r4: bytes 0-63 (sub_82FF6A00, the C runtime memcpy), the floats at 68-80 and
// 88-100, the words at 116-128; returns r3 (unchanged). Declines when the two 132-byte spans overlap (the memcpy's own
// order would then matter).
namespace n_82DE5CC8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kNcaaRecordCopy)) [[unlikely]] return false;
  const uint32_t d = ctx.r3.u32, src = ctx.r4.u32, sp = ctx.r1.u32;
  if (d - src < 132u || src - d < 132u) return false;
  // The record must not cover the frame the original writes (sp - 120 .. sp), nor wrap.
  if (d > 0xFFFFFF00u || src > 0xFFFFFF00u || sp < 128u || (d < sp && d + 132u > sp - 120u)) return false;
  s.Hand(kNcaaRecordCopy, 1);
  // The original's frame (2026-12-20, after the PC guard): r12 at -8, r31 at -16, r30 at -24, the back chain at -112,
  // and the memcpy's save of r3 (all 64 bits) at its own -8, sp - 120. Its three saves are of registers it never
  // loads first (the recompiled original zeroes them), so they store zero here too.
  const PPCRegister r12{}, r30{}, r31{};
  REX_DEAD_LR_SAVE(BANJO_HOT_STORE_D_U32(sp, -8, r12.u32));
  REX_DEAD_SAVE(BANJO_HOT_STORE_D_U64(sp, -16, r31.u64));
  REX_DEAD_SAVE(BANJO_HOT_STORE_D_U64(sp, -24, r30.u64));
  REX_CHAIN_STORE(BANJO_HOT_STORE_D_U32(sp, -112, sp));
  BANJO_HOT_STORE_D_U64(sp, -120, ctx.r3.u64);
  if (s.Stopped()) return true;
  if (!s.Note(d, 64u)) return true;
  std::memcpy(REX_RAW_ADDR(d), REX_RAW_ADDR(src), 64);
  REX_CARD(d);
  REX_CARD(d + 63u);
  uint32_t a[4], b[4], c[4];
  for (uint32_t k = 0; k < 4; ++k) {
    a[k] = rex::ppc::QuietSingleBits(REX_LOAD_D_U32(src, 68 + 4 * k));
    b[k] = rex::ppc::QuietSingleBits(REX_LOAD_D_U32(src, 88 + 4 * k));
    c[k] = REX_LOAD_D_U32(src, 116 + 4 * k);
  }
  if (!ncaa_rec::Words(base, s, d + 68u, a, 4) || !ncaa_rec::Words(base, s, d + 88u, b, 4) ||
      !ncaa_rec::Words(base, s, d + 116u, c, 4))
    return true;
  return true;
}
}  // namespace n_82DE5CC8
