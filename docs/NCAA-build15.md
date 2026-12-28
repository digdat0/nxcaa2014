# Performance Build 15 on Nintendo Switch

**December 24, 2026.** Build 15 was installed with original Test C and tested on Switch. See [performance history](NCAA-performance.md) for previous runs.

## Console results

**Build 14 remains the performance baseline.** In `E:\NXCAA2014LOGS\LOGS 12242026-160321`, `renut_001.log` is a byte-for-byte copy of the Build 14 log. Only `renut_002.log` has the Build 15 markers. Reports 1–6 cover startup and partial simulation. Reports 7–89 cover 831.3 seconds, 745.73 simulation seconds, 30,693 swaps and 22,371 processes. The profiler shows the same four cores and clocks as Build 14. Limiter wait averaged zero.

| Measure | Build 14 | Build 15 |
|---|---:|---:|
| FPS | 38.56 | 36.92 |
| Simulation speed | 93.02% | 89.71% |
| Updates/s | 27.91 | 26.91 |
| Simulation ms/process | 31.34 | 33.96 |
| Render thread busy ms/frame | 16.97 | 18.09 |
| Recording worker ms/frame | 5.52 | 6.41 |
| GPU busy ms/frame | 19.85 | 18.70 |
| GPU frames over 25 ms | 19.90% | 17.86% |
| Windows at ≥99% speed and ≥50 FPS | 1/103 | 0/83 |

Every measured process received the priority boost. There were zero restore failures, extra ticks or excluded deltas. The archived null-job dump dates to December 21. This run alone cannot establish long-term stability or visual correctness.

At 1,100–1,400 draws/frame, Build 14 averaged 37.78 FPS and 91.25% speed over 39 windows. Build 15 averaged 36.57 FPS and 90.34% over 57. Worker time rose from 5.94 to 6.70 ms/frame and GPU time rose from 18.07 to 18.45 ms/frame in this subset. These are window means. Similar draw counts narrow the gap without controlling for play type or camera.

### Where time went

| Inclusive timing | Overall | Below 90% speed (43 windows) | At least 95% (20 windows) |
|---|---:|---:|---:|
| Simulation site 16, `8352BC88` ms/process | 19.94 | 22.92 | 15.57 |
| Of which guest job waits | 7.34 | 8.87 | 5.33 |
| Simulation site 20, `82835768` ms/process | 4.74 | 4.92 | 4.35 |
| Render site 46, `82449228` ms/swap | 25.44 | 25.49 | 24.33 |
| Of which guest job waits | 3.82 | 4.06 | 3.27 |

Each column divides summed site time by all processes or swaps in that group. `82B64A28` rose from 26.52 to 29.50 ms/process. Its child `8352BC88` accounts for 59% of total process time. Of the 7.35 ms difference between slow and fast windows at that child, 3.54 ms fell inside guest job waits and 3.81 ms outside. Productive assists count as waits. Neither portion is guaranteed recoverable.

Site 31 reported `8247E820` in every selected window. Its child `82449228` occupied 25.44 of 25.74 ms/swap. That includes scheduling and waits. The 50 FPS budget is 20 ms/swap. Replay boundary kicks rose from zero to 1.67/swap. GPU frames over 25 ms became less frequent overall but averaged 28.39 ms versus 27.49 ms previously. Their last list grew from 5.01 to 6.79 ms. This run cannot isolate the effect of submission cadence, polling, instrumentation or scene mix.

## Recommended Build 16 work

1. **Start from Build 14 behavior.** Restore its assist polling and submission cadence for the next candidate. Keep targeted counters, sampling expensive nested timers. Retain the Build 7 boost, core preference, normal guest clock, predictor, pool guards, original Test C, 720p and crowd. No additional configuration sweep is needed.
2. **Reduce the cost of simulation site 16 first.** The generated code calls `8352B890` with masks 1, 2, 4 and 8. Measure each pass separately, including callback targets, completed assists and empty probes. Check whether the passes rescan unchanged entries. Reuse traversal work only where membership and order survive callbacks. Verify identical callback order, counts and completion semantics.
3. **Shorten the render loop in `82449228`.** Separate the cost of `82A956A0`, `8244C270` and indirect calls. Look for repeated preparation across adjacent draws. Batch only independent work and invalidate reuse on state or resource changes. Check draw order, shadows, field markings, replays and overlays.
4. **Trace expensive final GPU lists before changing kick thresholds again.** Record pass, resolve and copy counts by GPU bucket. Remove redundant transfers only after checking consumers and synchronization. Compare worker time and slow-frame frequency alongside FPS.

Use one comparable stadium run. Require improvement over Build 14 on both overall and similar-load results before promoting the candidate. Track the fraction below 90% speed, both-target windows, extra ticks, restore failures and any audio, graphics or stability regressions. The ultimate goal remains 30 simulation updates/s with at least 50 FPS.

## Playtest setup

Use the two files in `ncaa-base987/out/perf15/`. Back up the installed files, then place `nxcaa2014.nro` and `renut.toml` together in `/switch/nxcaa2014/`. Keep the existing game data and shader cache. The TOML is the original uncapped Test C, with the kick interval set to 200. The crowd and 1280×720 rendering remain enabled. The simulation still uses normal guest time and the Build 7 priority boost. The CPU predictor and pool crash fix remain in place.

Play a full stadium game with the same clocks as Build 14. Leave the frame limiter off. Include live downs, tackles, replays and transitions. Note visible stalls, animation or crowd errors, audio interruptions and any crash time. Save the new `renut_*.log`, `deko3d.log` and `rex/` together. Look for `[ncaa15]` to identify this run. Log numbers can restart.

## What changed

| Area | Implementation | What to check |
|---|---|---|
| Simulation | Skip four empty pointer slots at a time within the known table bounds. Guest code handles nonempty groups, tails and sentinels. | Compare time in the children of `82B64A28` on slow and fast downs. |
| Job dependencies | After two empty assists, check for completion three times. After five consecutive misses, allow eight checks. A successful assist clears the backoff. Timed waits and callbacks keep their normal path. | Compare guest wait time, assists, extra ticks and restore failures. |
| Rendering | A 32-slot index accelerates lookup in larger captured recording sets. Lookups validate the key and index and fall back to the ordered search on collision. | Site 31 identifies the call through `82ABC760`. The image suggests `8247E820`. Verify this in the log. |
| GPU submission | Count draws in each unique captured recording, including children. Each recorded draw adds one unit and each immediate draw adds two. At 400 units, request a kick and clear the budget. A queued run can trigger at most one kick. | Check boundary kicks per swap and GPU frames above 25 ms. The count estimates queued work because predication and repeated child execution can change actual draws. |

## Build 14 baseline

At 1,020 MHz CPU, 460.8 MHz GPU and 1,331.2 MHz memory, reports 7–109 covered 1,031.4 seconds, 39,770 swaps and 28,782 processes. There were zero extra ticks and zero priority restore failures. One of 103 windows met both targets. The Build 14 replay trigger never fired.

| Group | FPS | Game speed | Simulation ms/process | Child 82B64A28 ms/process | GPU ms/frame |
|---|---:|---:|---:|---:|---:|
| All | 38.56 | 93.02% | 31.34 | 26.52 | 19.85 |
| Below 90% speed, 33 windows with child data | 38.33 | 84.90% | 37.72 | 34.01 | 17.14 |
| At least 95% speed, 48 windows with child data | 39.41 | 98.59% | 28.52 | 23.90 | 21.08 |

The child accounts for 84.6% of overall simulation time inclusive of waits. The subgroup values average individual windows. Overall simulation figures use totals. The render wrapper took 24.18 ms/swap inclusive. Avoid adding nested times or treating GPU, render and simulation times as sequential.

## Reproduce the comparison

Run from the repository root in PowerShell.

```powershell
$log = 'E:\NXCAA2014LOGS\LOGS 12242026-160321\renut_002.log'
$first = 7
$last = 89
python -B tools/ncaa_pacing_report.py $log --first $first --last $last
python -B tools/ncaa_perf11_report.py $log $first $last
python -B tools/ncaa_perf11_report.py 'E:\NXCAA2014LOGS\LOGS 12242026-093511\renut_001.log' 7 109
```

Sites 0–22 cover simulation children, 31 covers the render wrapper target, and 32–91 cover render children. The target is the last observed address in a report. Guest wait time includes productive assistance inside `82488530`. Nested waits count once per thread. Remaining time can still include preemption or other waits. Sites under 1 ms per reporting interval are omitted. Compare whole sessions and similar draw loads before attributing gains.

## Local verification

| Item | Value |
|---|---|
| NRO | 137,823,584 bytes |
| ELF and NRO build ID | `f2d42057c1d8b0e0ea067aa2a691d26b49e5a48c` |
| NRO SHA-256 | `53c67744eb70eec7820beb81b56e6061af61ee8034822d7ba9aae0af55a988ad` |
| Test C SHA-256 | `7a0fed02f7caa9321a1c58765b34b77f4b817e22a66871ab2b2442ae373fdbea` |

The [build helper](../tools/build_ncaa15_verified.py) archives the NRO, ELF, map, original Test C, release log and predictor verification. [Code generation](../tools/switch_perf15.py) applies before pool guards. [Host checks](../tools/test_ncaa_perf15.py) covered 50,000 sparse walks, 83 corresponding child sites, bounded polling, nested waits and recording index reuse. Additional tests covered pacing, packet conversion, queue order and 800,000 pool operations. See the console results above for measured speed.
