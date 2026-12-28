# NCAA Football 14 — Near-Exact & Runtime Census Table

Recorded per [porting-a-360-game-prompt.md](porting-a-360-game-prompt.md) Steps 1, 5, and 7 on PC (`app/out/pc/renut.exe`, `BLUR_FPCR_ONE_MODE=OFF`) and Switch logs (`LOGS 12252026-180901`, `LOGS 12242026-093511`).

## Step 1 & Step 7 Runtime Census (`phase1a_runtime_census` + `phase1b_hotcount_stereo`)

| Prompt Item | Switch / Key | Measured Census Count | Verdict |
|---|---|---|---|
| **Step 1 (CG-13)** | `BLUR_FPCR_ONE_MODE` | 20/30 windows hit denormals (max 582/s of 52,794 regions/s). >90% in audio reverb/filter decay (`82BC8818` 47.2%, `82BDD508` 24.9%, `82BDABE0` 9.5%, `83176AE8` 9.0%). | **KEEP ON** on Switch (audio decay-to-zero is harmless; saves ~60k–105k `msr fpcr`/s). |
| **Step 7a #1** | `BLUR_NEAR_EXACT` (sNaN float copy stores) | **0** (cumulative) | **CLEARED — ENABLE** |
| **Step 7a #2** | `BLUR_NEAR_EXACT` (NaN -> int conversions) | **0** (cumulative) | **CLEARED — ENABLE** |
| **Step 7a #5** | `BLUR_NEAR_EXACT` (int cmp copying `XER[SO]=1`) | **0** (cumulative) | **CLEARED — ENABLE** |
| **Step 7a #17** | `BLUR_NEAR_EXACT` (div by 0 / `INT_MIN/-1`) | **0 / 0 / 0** (cumulative) | **CLEARED — ENABLE** |
| **Step 7a #41** | `BLUR_NEAR_EXACT` (float cmp with NaN) | **88** (cumulative) | **KEEP OFF** (`BLUR_NX_SKIP`) |
| **Step 7a #42** | `BLUR_NEAR_EXACT` (vector min/max diff lane) | **4,102 / 90,530,303** | **KEEP OFF** (`BLUR_NX_SKIP`) |
| **Step 7b** | `BLUR_NX_R1_ASSUME=1` | `r1` mirror: **204,170,213 calls, 101,704,330 LR checks, 0 differences** (`phase4_guard_verify`) | **VERIFIED — ON** |
| **Step 7c** | `BLUR_LOCALIZE_ABI_TRUST=1` | PC dense guard: **55,010,407 calls compared, 0 differences** (`phase4_guard_verify`) | **VERIFIED — ON** |
| **Step 7d** | `BANJO_GEN_*_ELIDE` / `SASRT_HOT_LR_ELIDE` | `-DSSASR_STALE_CENSUS=ON`: **118,650,000+ poison reads (`0xdeadbeef`)** and guest crash (`phase4_plain_verify`) | **FAILED CENSUS — KEEP OFF** |
| **Step 7e** | `SSASR_NON_EXACT` (loose loop barriers) | Pending `find_self_loops.py` diff on Switch ELF | **PENDING SWITCH ROUND 1** |
| **Step 7g** | `SSASR_RELAXED_FLOATS` | Non-single inputs to single ops: **0 / 108,521,523** | **HOLD** (visual-change option; requires user decision) |
| **Step 7h** | `REX_SSASR_PURE_FLUSH` | Denormal singles through float copies: **3,262** | **KEEP OFF** |
| **Step 7j** | `SSASR_CALL_RELOADS=1` | Stack forwards: **1,258,704 checked, 0 diff**; call reloads: **3,730,590 checked, 0 diff** | **VERIFIED — ON** |
| **Step 7l** | `THEFT4_HOT_MERGED_LOADS` | `banjo_hot_merged_loads_verify`: **4,194,304 checked, 0 differ** | **VERIFIED — ON** |
| **Step 6** | `RENUT_LATE_FORMS_CHECK` | `35,428,196` stack vectors + `2,474,467` vector lanes/words: **0 differences** | **VERIFIED — ON** |
| **Step 7q** | `banjo_renut_deferred_chain` | `1 devices (A39D0000), 1 threads`; `snapshot_deltas_verify`: **62,591 draws checked, 0 differ** | **VERIFIED — ELIGIBLE** |
| **Step 7k** | `kernel_handle_lookup_striped` | **4,868/s** (31–36/s lock taken) | **ON** (already enabled in `renut.toml`) |
| **Step 7k** | `kernel_critsec_direct_futex` | **102–131 waits/s** (15,265 enters/s) | **ON** (already enabled in `renut.toml`) |
| **Step 7k** | `thread_mutant_acquire_fast` | **0/s** | **KEEP OFF** |
| **Step 7k** | `thread_event_pulse_exact` | `PulseEvent` **0.0/s**, `SignalObjectAndWait` **0.0/s** | **KEEP OFF** |
| **Step 7k** | `REX_THREADING_HORIZON_WAITS` | Kernel calls: `NtYieldExecution` 2.82M, `KeDelayExecutionThread` 467k, `NtWaitForSingleObjectEx` 365k, `KeWaitForMultipleObjects` 101k | **PRIME CANDIDATE — TEST IN SWITCH ROUND 1** |
| **Step 5** | Audio stereo (`audio_speaker_config = 1`) | Default `0x10001`: FL/FR/RL/RR active. With `audio_speaker_config=1`: FL 1876, FR 1876, C 274, LFE 0, RL 1876, RR 1876 (game ignores config) | **KEEP DEFAULT** (`sub_82BDD508` already has Switch NEON fast path; XMA ~11% of 1 core). |
| **Step 5 / 7n** | `renut_edram_stencil` (`acted_census.py`) | **NEVER ACTED** across Switch deko3d logs | **SET `false`** in `renut.toml` |
| **Step 5 / 7n** | `sasrt_gpu_skip_cull_both` (`acted_census.py`) | **NEVER ACTED** across Switch deko3d logs | **SET `false`** in `renut.toml` |
| **Step 1 / 7m** | `ssasr_renut_host50` unmarked chunks | **0 misses**; `banjo_renut_snapshot_deltas_verify`: **5,014 draws, 0 differ** | **CLEAN** |
| **Step 7q** | `banjo_renut_deferred_chain` | `drawing since the start: 1 devices (A39D0000), 1 threads` | **ELIGIBLE — VERIFY ON PC/SWITCH** |

> [!NOTE]
> `phase1a_runtime_census` reached 3D pre-game (`185 draws/frame`) before exiting; we will re-confirm `#1, #2, #5, #17` = 0 in full stadium live play during Phase 4's verification run.
