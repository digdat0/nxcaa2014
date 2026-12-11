# First console runs of the rebased build, 10 December

Release NRO (build ID a0ef2e46), handheld, 1280x720, dynamic resolution off, CPU 1020 / GPU 460.8 MHz.
Live play = 10 s windows with render thread >= 11 ms and GPU >= 14 ms. Medians. Different plays in each run,
so differences of 1-2 fps are noise.

| Test | Setting | fps | 1 % low | render ms | GPU light / heavy ms | Result |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | baseline | 27.0 | 14.3 | 19.5 | 18.1 / 30.1 | crashed at 4.5 min |
| 2 | `banjo_system_core_xma` | 28.8 | 17.2 | 17.9 | 17.7 / 29.8 | audio glitches: drop |
| 3 | `switch_yield_backoff_us = 20` | 28.1 | 14.6 | 20.0 | 17.6 / 30.5 | menus felt laggy, no gain: drop |
| 4 | `renut_format_7e3_rg11b10` | 27.3 | 15.3 | 20.2 | 17.8 / 29.8 | white helmets, banding, no gain: drop |
| 5 | stack sampling | 26.2 | 16.3 | 18.6 | 18.1 / 28.6 | profile below |
| 6 | per-shader GPU costs | 27.4 | 16.5 | 18.9 | 17.7 / 29.1 | costs below |
| 9 Dec | previous build (4163c7ec, PGO) | 36.3 | 19.0 | 16.1 | median 21.4 | for comparison |

## The new build is slower than the previous one

About 27 fps against 36. The likely cause is that neither new NRO has PGO or LTO. Not proven: the plays and
settings of the 9 December run differ.

## Crash in test 1

`Call to invalid or unregistered function`, from `sub_831C7AD8`. That function drops a reference count and, at
zero, calls the object's third virtual function. The pointer it read was not a function, so the object was
already freed or overwritten. The cause is unknown. One crash in six runs.

The `[bad call]` line with the target and registers never reached the log: the process stops before the log
writer flushes. Also, `rex_app.cpp:282-285` has a dangling `else` that prints "No config file ... defaults"
after a config that did load.

## Test details

- XMA on core 3: decoder thread did move. Late decodes (kick-thread fallbacks) rose from about 5 to 32 per
  10 s, worst wait 8 ms.
- R11G11B10F: took effect (host format 78). It has no alpha channel, which fits the white helmets.
- Short yield backoff: logged menu latency does not differ from the baseline.

## CPU (test 5)

Cores 0-2 are about 86 % busy in live play and core 3 about 60 %.

| Thread (role from its samples) | % of a core | What it runs |
| --- | --- | --- |
| submission | 69 | engine device code, `CaptureDelta`, `QueueDraw` |
| simulation | 59 | recompiled game code, flat (top function 3 %) |
| renut render (core 1) | 53 | `FastDrawLocked` 25 %, `FillTextures` 9 %, `CompleteLevelReadbacksLocked` 9 % |
| unidentified game thread | 37 | `sub_82BDD508` 22 %, with `82BE3068`, `82BDB078`, `82BD9A58` |
| three job threads | 18-19 each | the same set (`83166148`, `83176AE8`, ...) |

## GPU (test 6, ms per frame)

| Work | light view (18.1) | heavy view (28.8) |
| --- | --- | --- |
| 720p scene draws | 7.2 | 11.2 |
| 720p full-screen passes | 4.4 | 7.0 |
| colour resolves | 3.6 | 4.9 |
| half and quarter size post | 1.6 | 3.3 |
| present, depth resolves, shadows | 1.2 | 2.2 |

## What this changes in the plan

1. PGO + LTO for the rebased build comes first. Put the crash-log flush into the same training build.
2. Remove R11G11B10F from the GPU items. The GPU still needs resolve and full-screen pass work.
3. Moving work to core 3 stays open, but not the XMA decoder as it is.
