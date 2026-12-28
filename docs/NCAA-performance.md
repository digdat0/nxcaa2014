# NCAA Football 14 on Switch — performance through Build 15

**December 24, 2026.** Build 15 trailed Build 14 on hardware. Build 14 leads on uncapped simulation speed. Build 10 leads on average FPS. Build 8 remains the reference for gameplay feel. The target is full simulation speed and 50+ FPS together in a stadium game, then 60 FPS.

## How playable speed came back

Build 6 exposed a misleading result. The counter reached roughly 48 FPS while the game felt like slow motion. Input responded promptly and physics looked consistent. The older estimate of about 64% game speed predates the direct clock measurements below and should only be used as context.

**Is there a speed multiplier?** The [runtime](../sdk/src/system/runtime.cpp) sets `chrono::Clock::set_guest_time_scalar(1.0)`. Test C has no speed override. The pacing hook reads the elapsed time after the game advances its clock. It never increases the delta. Gameplay felt faster because the simulation completed more of its normal updates per real second.

The game normally advances its simulation about 30 times per second. Rendering can present several frames between updates. A higher presentation rate can therefore coexist with players moving too slowly across the field. A swap without a new tick can still show interpolated motion.

**Build 7 gave the simulation time to run and made its progress measurable.**

1. [The generated hooks](../tools/switch_perf7.py) wrap the in-game simulation process at `0x82835178`. [Process](../app/src/cpu/ncaa_pacing.h) raises the normal guest thread's priority one step from `0x3B` to `0x3A` for the outer call and restores it on exit. Worker priorities stay unchanged.
2. The hook at `0x82B65DC0` measures the delta actually added to the simulation clock. The in-game render path at `0x8283EED8` and presentation counters track separate work. Sampled waits at `0x82488530` distinguish productive job assists from unsuccessful attempts.
3. The player reported near-normal movement even though the display was visibly below 60 FPS. Across 721.2 seconds, the game advanced 655.97 simulation seconds. All 19,679 measured process calls received the boost, with zero restore failures and zero extra ticks. About 30% of swaps had no new tick. The recovery used the game's own time steps without forcing catch-up updates.

Build 8 retained the improved feel. It added a preference for core 2 with migration allowed across all four cores (mask `0xF`). Keep simulation away from competing swap and render work where possible. The player briefly wondered whether play had become too fast. The measured average was still below real time. These were separate games with multiple changes, so the individual contribution of each change remains uncertain.

## Console evidence

Test C, 1280×720, full stadium and crowd. Each row covers a contiguous in-game interval including replays and transitions. Exclude startup and menus. Use continuous live downs for judgments about player movement. Practice omits stadium load and cannot establish full-game performance.

| Build | Log / reports inclusive | FPS | Speed | Updates/s | ms/process | Render ms/frame | GPU ms/frame | Both targets |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 7 | 008 / 9–80 | 38.52 | 90.96% | 27.29 | 32.24 | — | — | 0/72 |
| 8 | 009 / 7–59 | 37.30 | 91.08% | 27.32 | 33.09 | 18.31 | 19.03 | 0/53 |
| 9 | 010 / 7–123 | 37.29 | 91.01% | 27.30 | 32.36 | 18.47 | 18.85 | 0/117 |
| **10** | **011 / 9–69** | **39.22** | **91.70%** | **27.51** | **32.55** | **17.52** | **18.53** | **1/61** |
| 11 | 012 / 20–134 | 37.28 | 89.94% | 26.98 | 33.16 | 18.71 | 18.45 | 0/115 |
| 12 uncapped | 013 / 11–46 | 37.82 | 92.85% | 27.85 | 29.54 | 17.58 | 20.29 | 0/36 |
| 13 | 014 / 12–108 | 37.91 | 91.60% | 27.48 | 31.61 | 17.12 | 19.14 | 0/97 |
| 14 | 001 / 7–109 | 38.56 | 93.02% | 27.91 | 31.34 | 16.97 | 19.85 | 1/103 |
| 15 | 002 / 7–89 | 36.92 | 89.71% | 26.91 | 33.96 | 18.09 | 18.70 | 0/83 |

Speed is total simulation seconds divided by elapsed seconds. FPS is the mean reported frame rate over roughly ten-second windows. Both targets counts windows reaching at least 99% speed and 50 FPS together. The sole qualifying Build 10 window averaged only 424 draws/frame. No run above logged extra ticks. A dash means the figure was omitted.

Build 11 regressed despite a slightly lower mean GPU time. Restricting the comparison to 1,100–1,400 draws/frame still favored Build 10 (38.77 FPS and 91.04% versus 37.09 FPS and 89.67%). Draw count only approximates scene complexity.

At 39.22 FPS the effective frame interval is 25.50 ms. Reaching 50 FPS requires recovering about **5.50 ms** along the critical path. Simulation has a separate 33.33 ms budget per update, including delays between calls. CPU and GPU work overlaps. Adding their timings or projected savings overstates the opportunity.

## What Build 12 changes

- Restores the priority boost across the whole simulation process. Build 11 logged 52,824 priority release/restore pairs inside waits. After two empty assists, Build 12 allows three completion probes in unbounded, callback-free waits. Keep the watchdog and callback paths intact.
- [Command capture](../app/src/renut_engine/gpu/guest/command_buffers.cpp) follows indexed child recordings and estimates queued draws. Dense draw-state copies return to the Build 10 approach.
- [Submission cadence](../app/src/renut_engine/gpu/ncaa_submission.h) includes immediate and eligible queued draws. Up to four extra submission requests per frame aim to start GPU work earlier without splitting a recorded buffer.
- [Phase timing](../tools/switch_perf11.py) now covers the hot simulation and render implementations at `0x82B656B0` and `0x8250F7D0`. Build 11's cold-path hooks missed these calls. Empty reports did not establish zero cost. Check `[ncaa11]` phase totals and `[ncaa12]` submissions. Nested timings are inclusive.

Build 11 checkpoint is `c66b120` (tag `build-2026-12-23-perf11`). Build 12 checkpoint is tagged `build-2026-12-23-perf12`. FTP readback verified both active files under `/switch/nxcaa2014/`. The previous executable is saved as `nxcaa2014-before-87950138.nrobak`.

| File | SHA-256 |
|---|---|
| `nxcaa2014.nro` | `e51cc37f787089706474b136fcfcb6e9d33d877d67728b1166877bb6b7f4a2e9` |
| `renut.toml` | `7a0fed02f7caa9321a1c58765b34b77f4b817e22a66871ab2b2442ae373fdbea` |

## Build 12 console results

Archive `LOGS 12232026-202603`, file `renut_013.log`. The menu opened at 20:23:43 and saved one setting at 20:23:53. Exclude reports 47–48 that overlap the change. The log shows limiter waits rising from zero to an average 360 ms per second. The release includes the original Test C configuration.

| Reports | FPS | Speed | Updates/s | ms/process | Render ms/frame | GPU ms/frame |
|---|---:|---:|---:|---:|---:|---:|
| 11–46 before menu | 37.82 | 92.85% | 27.85 | 29.54 | 17.58 | 20.29 |
| 49–61 near 30 FPS | 29.73 | 96.42% | 28.93 | 26.52 | 16.38 | 19.22 |

The faster simulation under the cap coincided with lower draw counts and different scenes. This suggests contention but cannot isolate the cause. Reports 11–61 showed zero extra ticks, zero priority restore failures and no window meeting both targets. In the 1,100–1,400 draw range before the menu, 14 windows averaged 37.66 FPS and 89.86% speed. Build 10 still leads that comparison.

Simulation site 30 (`82B65DC0`) consumed 24.02 ms/process inclusive over the full interval. Before the menu, render sites 109 and 110 took 24.65 and 1.51 ms/swap. With the limiter they took 20.90 and 12.40 ms/swap. Trace children and waits before attributing those totals to arithmetic or GPU work.

## Builds 13 and 14 on hardware

Build 13 moved uniform comparisons to the command worker and restored immediate submission cadence. It reused 96.8% of gather layouts. Build 14 combined byte swapping, exceptional value handling and comparisons, reused the preceding parent matrix in animation chains and simplified queue selection. Worker time fell from 6.02 to 5.52 ms/frame. The share of GPU frames above 25 ms changed from 20.1% to 19.9%. The Build 14 replay trigger never fired.

At 1,100–1,400 draws/frame, Build 13 had 58 windows at 37.35 FPS and 92.36% speed. Build 14 had 39 at 37.78 FPS and 91.25%. Scene differences limit what can be attributed to individual changes.

| Build | Archive under `E:\NXCAA2014LOGS` | File |
|---|---|---|
| 12 | `LOGS 12232026-202603` | `renut_013.log` |
| 13 | `LOGS 12232026-223315` | `renut_014.log` |
| 14 | `LOGS 12242026-093511` | `renut_001.log` |
| 15 | `LOGS 12242026-160321` | `renut_002.log` |

## Build 15 evaluation

Build 15 lost 1.64 FPS and 3.31 percentage points of game speed versus Build 14. At 1,100-1,400 draws/frame the deficits were 1.21 FPS and 0.91 points. Overall GPU time fell while simulation, render and worker times rose. The comparison cannot isolate individual changes.

For Build 16, use Build 14 polling and submission as the baseline. Prioritize the four passes through `8352B890` under simulation site 16, then the render loop at `82449228` and expensive final GPU lists. See [Build 15 measurements and implementation checks](NCAA-build15.md#recommended-build-16-work).

## Longer-term engineering work

Preserve the CPU predictor, [pool crash fix](../app/src/cpu/ncaa_pool.h), simulation pacing, Test C, on-field image quality, crowd and 720p. Treat these as candidates. Choose implementations from measured costs before committing to a rewrite.

| Priority | Opportunity | Evidence to require and correctness checks |
|---|---|---|
| 1 | Replace costly translated routines with native ARM64 or NEON | Rank hot calls by total time during slow downs. Inspect animation matrices, visibility, collision, vector math and conversions only where profiles justify it. Compare outputs with guest code including byte order, aliasing and floating-point edge cases. |
| 2 | Compile reusable draw packets and retain static geometry on the GPU | Measure repeated recordings and uploads. Cache invariant work, patch dynamic constants and invalidate on resource writes, state changes or buffer reuse. Check nested inheritance and GPU lifetimes. |
| 3 | Move independent preparation off the render thread | Profile headroom on core 3 alongside staging and audio. Batch vertex conversion, index processing and validation. Preserve submission order and measure waits, simulation speed and audio stability. |
| 4 | Reduce GPU copies, resolves and late submissions | In Build 10, 12.7% of GPU frames exceeded 25 ms, averaging 28.73 ms. Their final list averaged 8.25 ms versus about 0.56 ms on faster frames. Check Build 12's distribution first. Trace target readers before skipping a resolve, merging passes or dropping a barrier. Compare field, shadows, replays and overlays. |
| 5 | Refresh profile-guided compilation | Existing PGO is enabled. Retrain on representative gameplay after hot paths stabilize, verify profile coverage and compare equivalent scenes. |

## Reproduce and extend the comparison

Local archives under `E:\NXCAA2014LOGS` contain Build 7 in `LOGS 12232026-083832` and Builds 8–11 in `LOGS 12232026-182633`. Log numbers are session identifiers. Confirm the executable and configuration before assigning a build. From the repository root in PowerShell, reproduce the Build 10 and 11 comparison with the following commands.

```powershell
$archive = 'E:\NXCAA2014LOGS\LOGS 12232026-182633'
python -B tools/ncaa_pacing_report.py "$archive\renut_011.log" --first 9 --last 69
python -B tools/ncaa_perf11_report.py "$archive\renut_012.log" 20 134
python -B tools/ncaa_perf8_compare.py "$archive\renut_011.log" "$archive\renut_012.log" --baseline-range 9 69 --candidate-range 20 134
```

For future builds, list all windows with the pacing script first. Record the inclusive range, scene mix, clocks and tester feedback. Compare the whole interval and similar draw loads against Builds 14 and 10. Check slow live downs, extra ticks, restoration failures, faults and rendering artifacts. Retain a change only if it protects gameplay speed and improves the measured bottleneck.
