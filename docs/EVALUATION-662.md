# The rebased code against the console logs: what will not perform for this game

2026-12-10. A read of the `ultimate` tree (base port 662) against the console runs in `E:\NXCAA2014LOGS`, mainly
`12092026-2109`. "Measured" means the log says it. "Read" means the code says it. Nothing here has been measured on
the console with the rebased build yet.

## A. Features that are on, or planned, and do nothing for NCAA 14

| # | What | Evidence | What to do |
|---|---|---|---|
| A1 | **SMAA never runs.** `banjo_renut_smaa` is on and in the game menu, but it starts after a final composite shader listed in `banjo_renut_smaa_after_ps`, and the list holds Nuts & Bolts' hash | Measured: "SMAA ... 0 frames" in every window of the six latest runs | Either list NCAA's composite hash (a picture gain that **costs** GPU time), or turn it off and hide the menu row. Off is right while 60 fps is the goal |
| A2 | **The post ping-pong (`ssasr_handover_pingpong`) cannot act.** Its cover proof accepts only vertex shader `A2FA447B39FB3C75` with a 3-vertex rectangle list, Sonic Racing's | Read: `PingPongCoverLocked`, `render/draw.cpp` | The architecture plan's E2 gain does not come with the rebase. The proof has to be generalised to NCAA's full-screen pass first |
| A3 | **`switch_yield_wake_on_progress` is inert.** It wakes pollers when the title calls `RexProgressBump`, and no NCAA hook calls it | Read: no caller in `app/` or `sdk/` | Drop it from the measurements. The polling fix is the native wait (A5 of the plan) or `switch_yield_backoff_exempt` / `_us` |
| A4 | `audio_client_workers` (on) | Measured: NCAA registers one render client | Nothing to gain or lose |

## B. Real costs with an easy answer

| # | What | Evidence | Change | Worth |
|---|---|---|---|---|
| B1 | **Resolves are mostly still copied.** 65 % of the colour resolves the hand-over skips are drawn after all, nearly all because the next draw writes the target | Measured: 311,663 skipped, 201,790 drawn after all (59 windows); resolves 3.8 ms of a 26.9 ms GPU frame | Generalise the cover proof (A2) to NCAA's pass | About 1-1.5 ms GPU. Code work; the best exact GPU item found |
| B2 | **The depth hand-over saves nothing.** 96 % of the depth resolves it defers are drawn later anyway | Measured: 20,570 deferred, 19,845 drawn after all | `banjo_deko3d_depth_handover = false`, one ABBA | Near 0. Less bookkeeping only |
| B3 | A per-draw check that never fires | Measured: `sasrt_gpu_skip_inert_draws` skipped 0 draws in all 1,069 windows of all runs | `= false` | About 0.1 ms render thread |
| B4 | Whole-device checks while recording | Measured: 0 chunks changed without a mark, in every run | `banjo_renut_tags_check = 256` | About 0.05 ms on the recording thread |
| B5 | Report and counter costs in play | Read: `switch_perf_count_calls` is on by default. Measured: the 10 s report takes 2.4 ms on the game thread on average, 16 ms at most | Player settings: `switch_perf_count_calls = false`, `log_level` off, `renut_gpu_profile = 0` | A hitch every 10 s gone; small steady gain |

## C. Corrections to the architecture plan

- **Core 2 is not free for the render-submission thread.** The ring cleaner is pinned there at the game threads'
  priority, and `banjo_background_compile_core` defaults to 2 (measured: "ring cleaner at priority 0x3B, pinned to
  core 2"). The placement test needs `banjo_background_compile_core` moved (1, beside the render thread, is the first
  try).
- **E2 is code work, not a switch** (A2, B1).
- **M3 loses `switch_yield_wake_on_progress`** (A3).

## D. Port settings

`KATAMARI_BUILTIN_CONFIG` is OFF, so this port compiles in no settings of its own. Every tuned key depends on the
`renut.toml` on the SD card, and a new player gets the base's defaults. When B2-B5 are proven, they belong in a
compiled-in NCAA defaults file, with a player file holding only the choices.

## E. Seen, not explained

- 300 slow SD reads in the 2109 run (mean 14 ms, longest 84 ms), mostly `qkl_stream.AST` and `qkl_cache.AST`. Which
  thread waits on them is not known. A possible source of hitches, not of average frame rate.
- The XMA kick costs the calling thread about 19 ms a second although the decode runs elsewhere. Small.

## F. Build process

A manual `codegen.ps1` + `post_codegen.py` before the first PC build is wasted time: the PC build runs both again
itself (about 70 minutes for post_codegen on this PC). Run `build_pc.bat` directly.

## What the build showed (2026-12-10)

- PC build, shader package (601 of 601 compiled), device shader cache (629 variants, 0 failed), everyday NRO and
  release-shader NRO all built with no errors. Each NRO took about 95 minutes from scratch.
- `out/deko3d_tools` uses RenderDoc's SPIRV-Cross (9c3c8e2c), not the 22b22f56 the web installer pins. Vertex shader
  GLSL is the same from the same SPIR-V; pixel shader GLSL differs in how some temporaries are written (one shader
  diffed). Build the pinned revision before comparing PC and installer shaders byte for byte.
- Neither NRO has been run on a console or an emulator, and `tools/run_pc_verify.ps1` was not run.
