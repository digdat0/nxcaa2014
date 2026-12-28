# Switch performance review after Build 15

December 24, 2026 | NCAA Football 14 | Xbox 360 static recompilation with ReXGlue and Renut on deko3d

## Assignment for the next agent

Conduct an independent architecture review. Steve accepts Build 14 as the working reference. He wants a material improvement in real stadium gameplay with as few console rounds as possible. The immediate goal is normal simulation speed and sustained 50+ FPS together, then 60. Start with evidence and a proposal. The previous Build 16 recommendations are hypotheses. There is no commitment to that design or a request here to deploy, revert or release.

Keep the original uncapped Test C, 1280x720, full crowd, field quality, controller response, audio, CPU predictor and pool crash protection. Preserve normal guest time, physics and the gameplay recovery from Builds 7 and 8. Practice, menus, artificial time scaling and duplicated presentations cannot establish success.

## Protect the working state first

- PowerShell root is `E:\xbox360\NCAA14\ncaa-base987`, branch `base-sync-987`. HEAD `97103159` is Build 12. Builds 13 through 15 share a dirty working tree with untracked source, tests, PGO files and other user work. Inspect `git status --short` and `git diff --stat`. Preserve tracked and untracked work before any future edits. A hard reset would lose work and still fail to recover Build 14.
- Last verified Switch deployment was **Build 15**. No rollback was performed. The known playable pair is `out/perf14/nxcaa2014.nro` (137,807,200 bytes) and `out/perf14/renut.toml` (850 bytes). Both were rehashed against `out/perf14/verified.txt`. The ELF build ID is `0549c27998f490657ee232cb74526bfe0332ad0d`. Preserve the ELF, map and release log alongside them. If asked to restore gameplay, use that archived pair in `/switch/nxcaa2014/` and verify readback. Preserve saves, data and shader cache.
- The Build 14 helper uses current sources. Running it now cannot prove Build 14 equivalence and risks overwriting the archive. For a future candidate use fresh output paths. Review Build 15 changes in `tools/post_codegen.py`, `tools/switch_perf15.py`, `app/src/cpu/ncaa_pacing.h`, GPU recording lookup, submission, command buffers and frame stats. Compare against archived ELF behavior. Label any reconstruction explicitly.

## Evidence to reproduce

Logs are under `E:\NXCAA2014LOGS`. CPU 1020 MHz, GPU 460.8 MHz, memory 1331.2 MHz, four cores. Check clocks in each rex profile. Report numbers are inclusive.

| Build | Folder and log | Reports | FPS | Speed | Process ms | Render busy ms | GPU busy ms |
|---|---|---|---:|---:|---:|---:|---:|
| 10 | LOGS 12232026-182633 / renut_011.log | 9-69 | 39.22 | 91.70% | 32.55 | 17.52 | 18.53 |
| 14 | LOGS 12242026-093511 / renut_001.log | 7-109 | 38.56 | 93.02% | 31.34 | 16.97 | 19.85 |
| 15 | LOGS 12242026-160321 / renut_002.log | 7-89 | 36.92 | 89.71% | 33.96 | 18.09 | 18.70 |

```powershell
$a = 'E:\NXCAA2014LOGS\LOGS 12242026-093511\renut_001.log'
$b = 'E:\NXCAA2014LOGS\LOGS 12242026-160321\renut_002.log'
python -B tools/ncaa_perf8_compare.py $a $b --baseline-range 7 109 --candidate-range 7 89
python -B tools/ncaa_perf11_report.py $b 7 89
```

The latest folder also contains a duplicate of Build 14. Look for `[ncaa15]` in the new log. At 1,100-1,400 draws/frame Build 14 still led 37.78 FPS / 91.25% to 36.57 / 90.34%. Games differ in camera, plays and replay mix. Neither run isolates a single change. Only 1/103 Build 14 windows and 0/83 Build 15 windows reached 99% speed and 50 FPS together.

## What the work established

- Build 7 raised simulation priority one step during `82835178` and measured actual clock advancement at `82B65DC0`. Build 8 preferred core 2 with migration allowed. Steve reported a major improvement in feel. About 30 simulation updates/s is normal. Rendering can interpolate between ticks. Verify both metrics independently.
- Builds 9-14 explored recording, staging, CPU hot paths, submission and uniform reuse. Build 14 combined conversion and comparison on the worker, reused animation matrices and simplified queue selection. Build 15 changed empty-assist polling, sparse walks, recording lookup, kick cadence and timing instrumentation together. Lower overall GPU busy time coincided with slower gameplay. No single culprit was isolated.
- Build 15 alone measured `82B64A28 -> 8352BC88` at 19.94 ms/process inclusive, 7.34 inside guest waits including productive assists. Slow versus fast windows differed by 7.35 ms here. Four calls to `8352B890` use masks 1, 2, 4, 8. Verify semantics before assuming duplicated work. Render path `82ABC760 -> 8247E820 -> 82449228` took 25.44 ms/swap in the last child, including 3.82 in waits. Scheduling, synchronization and nested work inflate inclusive totals. Do not transfer these timings directly to Build 14.

## Independent review method

1. Before reading older proposals, sketch the dependencies from simulation tick through jobs, command generation, staging, GPU execution and presentation. Identify where the next tick or frame is actually blocked. Separate useful CPU work, preemption, dependency waits, GPU starvation and queue backpressure. State what ten-second aggregates cannot resolve.
2. Budget from Build 14. Its effective 25.93 ms interval needs about 5.93 ms recovered for 50 FPS and 9.27 ms for 60. Simulation gets 33.33 ms including gaps between calls. Explain why 31.34 ms inside the process can coexist with 93% speed. Never sum overlapping savings. Check slow downs and frame-time tails separately.
3. Develop competing explanations. Test whether the apparent hot functions are mostly waiting on other producers. Examine guest job ownership, core contention and translation overhead. Independently consider changing render command representation, eliminating repeated state translation, reducing memory traffic, or overlapping safe preparation with GPU work. Trace resource lifetimes, barriers and readbacks before suggesting removal. Include an alternative outside the current hot-function plan and a case for keeping Build 14 unchanged.
4. Then read [performance history](NCAA-performance.md), [Build 15 evidence](NCAA-build15.md), [older review](REVIEW-60FPS-1220.md) and [historical handoff](HANDOFF-60FPS.md). Challenge prior conclusions using logs, source and generated ARM64. Identify already attempted ideas and explain what would materially differ.
5. Return a ranked shortlist with evidence for and against, plausible non-overlapping millisecond bounds, confidence, failure modes and the cheapest disproof for each. Mark unknowns explicitly. Choose one coherent next experiment. If traces are essential, specify bounded sampling with frame and job IDs in one candidate. Avoid a configuration sweep. Give a validation and rollback plan covering comparable stadium play, speed, frame pacing, audio, visual correctness, extra ticks, restore failures and crashes. Do not promise 50 FPS from inclusive timings.
