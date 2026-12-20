# Review toward 55-60 fps (2026-12-18)

**Correction (same day): `docs/CONSOLE-RUN-1210.md` was missed.** Two items below were already tested on the console
on 10 December and dropped: `switch_yield_backoff_us = 20` (no gain, menus felt laggy) and `renut_format_7e3_rg11b10`
(white helmets, banding, GPU 17.8 / 29.8 ms vs 18.1 / 30.1: no gain). So the GPU is not limited by the scene target's
bytes, and the "memory-bound" reading below is wrong for the scene target. Items 4 and P1 are withdrawn.

Sources: `E:\NXCAA2014LOGS\LOGS 12182026-155256` (renut_016.log, profiled), `-152549` (renut_015.log),
`-122100` (renut_014.log and `rex\rex_profile.log`, 142 gameplay windows of stack samples), symbols from
`app/out/switch-pgo-use/renut` (built 07:23, matches build 230cc959 in the log header). Gameplay window = 10-s window
with more than 700 draws a frame and under 58.5 fps. Nothing was built or run.

## 1. Where the analysis is wrong or biased

| Claim | Finding | Evidence |
|---|---|---|
| GPU 18.8 ms a frame | **About 21 ms.** The per-shader profile times only about 1 frame in 8 (3,953 frames over 74 gameplay blocks); its gameplay blocks average 20.4 ms. The renderer's own counter (sum of command-list spans, gaps left out, `video.cpp` `CollectGpuTime`) says 21.0 ms in the same run and 21.7 ms in the clean run | renut_016: 73 windows, GPU 21.0; renut_014: 152 windows, GPU 21.7 |
| GPU is the limit; the CPU is done | **Both are at the limit.** Frame 23.7 ms vs GPU 21.0: the GPU is idle about 3 ms a frame, and the game thread waits on Swap's frames-ahead limit only 80 ms/s (8 % of the time). Windows with GPU under 17 ms still run only **46.7 fps (21.4 ms)**: that is the CPU floor. Windows with GPU over 23 ms run 38 fps | renut_016 windows bucketed by GPU ms; `#37's census` in renut_014 |
| Guest code is flat (top function 4 %), so no CPU lever is left | **Flat by function, not by subsystem.** The critical thread `#3AE` (82 % CPU) spends **56.5 % in the engine's device layer at 0x82440000-0x82490000**, 14.3 % in Renut's capture code, 4.6 % memmove/memset, 2.0 % `RexSiteFind`. About 75 % of the critical thread (about 14.5 ms a frame at 42 fps) is draw submission | `rex_profile.log` samples of 142 windows |
| CPU 280-380 % has headroom | **It runs out at about 50 fps.** CPU total by fps: 277 % (<38), 317 % (38-42), 330 % (42-46), 350 % (46-50), 340-355 % (50+). Core time is about 68-75 ms a frame; 60 fps leaves about 57 ms usable on 4 cores. Every thread's work counts, not only the critical one | profile window headers, both 122100 and 155256 |
| `banjo_system_core = 2`: +1 fps | **Within run-to-run noise.** My filter gives 40.3 (core 1) vs 40.9 (core 2); the profiled run with the same settings as the second gives 42.1. Different plays in each session, about ±1 fps. Keeping it is fine; the number is not a proof | renut_014 / 015 / 016 |
| The hand native for `82467FD8` is in | **Check that it is dispatched.** `__imp__sub_82467FD8.constprop.0` is still 3.2 % of `#3AE` (4.3 % before the native, 12-12 log) | hand.txt, samples |
| "No pixel-identical speed-up" on the GPU | **Partly right, for one reason the docs never use.** The old overclocked log (GPU clock x2, memory +20 %) gave GPU 17-18 vs 19.5 ms: it scales with memory, not the core clock. So shader-ALU work will not pay; bytes will. Colour targets are already hardware-compressed (`plume_deko3d.cpp:797`) | REVIEW-60FPS.md §2, LOGS 12042026-1516 |

Missing from the analysis:
- About 390 draws a frame shade almost no pixels and cost about 1.05 ms of GPU (`3ED0D30D` 13.6 draws, 0 pixels, 0.27 ms, i.e. 20 us a draw; `D81E24BE`, `07C57339`, `3F6783C2` 86-182 draws each). That is per-draw or vertex cost.
- `7E0B51C9` runs about 1 frame in 10 and costs about 6.6 ms each time. That is a spike source for the 1 % lows.
- The 12-09 review's measurements never ran: M2 (frame cap 30/off, per-frame vs per-second CPU), M4 (yield backoff), M5 (heavy-frame split), M7 (ring writes nobody reads). The game's own draw switches (crowd, stadium, sideline) were never measured either.
- Small CPU waste on saturated cores: XMA decoder 35 % in `_malloc_r`/`_free_r`; `renut stage` 39 % self time in `record::Worker()` with 2,013 short sleeps a second on core 3; mixer `#3A3` 31 % of a core (30 % in `sub_82BDD508`), now sharing core 3 with game threads.
- Swap interval 1 on a 60 Hz panel: a frame that misses 16.7 ms is shown for 33.3 ms. "55-60 locked" really means the 90th-percentile frame under 16.7 ms. Today it is 29.5 ms (median 23.7).

## 2. What 60 needs

| Limit | Now (mean / heavy windows) | 60 fps needs |
|---|---|---|
| CPU critical path (`#3AE`) | about 21 ms floor | 15-16 ms: **-5 to -6 ms** |
| GPU | 21 / 26 ms | 15.5 ms: **-5.5 / -10 ms** |
| Total core time | 68-75 ms a frame | 57 ms: **-15 to -20 %** |

Both sides must move. Cutting either one alone stops at about 47 fps.

## 3. Ranked next steps

### Pixel-identical

| # | Change | Proof | Expected | Effort / runs | Risk |
|---|---|---|---|---|---|
| 1 | **Engine device layer on `#3AE`**: first read the generated code of `sub_8246A470`, `82469370`, `8246B6C8`, `82466300`, `82472880`, `82469748`, `8247C648`, `8246D838`, `82467DB8`, `8245EAE0`, `82469998`, `8245BC48` (28 % of the thread). Do M7 at the same time: any store into the guest ring that Renut never reads gets skipped instead of sped up. Then hand natives (`app/src/cpu/hot/hand.txt`, `banjo_hand_natives.h`), and confirm `82467FD8` is dispatched | PC side-by-side (`out/hand_tests`), then `#3AE` share of samples on the console | -2 to -4 ms on the critical path: light windows 47 -> 52-55 fps | 1-2 weeks, 1 run | correctness; the guard tools cover it |
| 2 | **Core-time cleanup** (one build, together with 1): XMA decoder frame/packet buffer reuse (`rex::audio::XmaContext`); `record::Worker()` wait on an event instead of sleep-polling; the drafted mixer native `sub_82BDD508` | CPU total % at matching fps; core 3 idle % | about 0.3-0.4 of a core freed: +1-2 fps where CPU saturates (46+ fps windows) | 2-3 days, same run | low |
| 3 | **Resolves**: `ssasr_handover_pingpong = true` (toml; present in `draw.cpp:27965`, off). Draw into the copy's image instead of copying when the next draw overwrites it | `resolves` ms in the GPU profile (now 1.7-3.1) and the `[take]` line | -0.8 to -1.5 ms GPU | no build, same run | interaction with `nxcaa_fullscreen_take` untested |
| 4 | **Polling**: `switch_yield_backoff_us = 20` (toml, now 100). M4 of the 12-09 review | `#3AE` kernel-wait %, fps | 0 to -1.5 ms on the critical path | no build, same run | more spinning on cores that are already full; can be negative |
| 5 | **Zero-pixel draws** (about 390 a frame, about 1 ms GPU) and the `7E0B51C9` spike: identify them in a PC capture (occlusion queries, depth-only, or empty draws the engine sends) | GPU profile lines | 0.5-1 ms GPU, plus the 1 % lows | 2-3 days | depends on what they are |

**Item 1 checked the same day (corrected).** The 56.4 % is spread over 472 symbols. The top 10 are 25.5 % of the thread, and that includes callees inlined into their copies (no line info in the ELF to split them). The top functions are orchestrators (`8246A470` binds a material and calls a dozen functions) or pointer walks (`8245BC48` walks linked lists of parameter blocks), not arithmetic a native can shrink. Realistic gain of natives: about 1-1.5 ms, not 2-4. One sure fix found: `localized.txt` was empty, so the two existing natives had no hook of their own. `82467FD8` never ran (every caller refuses to inline it), and `82469110` ran only inside 36 caller copies. Both now have a line there, which takes effect after codegen plus a full `post_codegen.py`.

Run 1+2 as one build, and 3+4 as toml keys in the same console session. Compare against the 165-window clean run, using at least 150 gameplay windows. Do not use in-run A/B halves: the 12-18 sweep showed a +2 ms bias.

Realistic pixel-identical end state: light play 52-55 fps, heavy play 42-45. GPU stays at 19-24 ms. That is not 55-60.

### Picture-changing (the user decides)

| # | Change | Expected | Note |
|---|---|---|---|
| P1 | `renut_format_7e3_rg11b10 = true` (toml) | -2 to -4 ms GPU (the GPU follows memory bandwidth) | The largest GPU lever. First grep the translated shaders for reads of the scene target's alpha (the 360's 2-bit alpha is lost) |
| P2 | Measure the game's draw switches (byte struct at `[[0x83E9AD04]]`: +4 crowd, +16 seats, +17 sideline, +18 stadium) as a live menu row in build 1 | Unknown. It cuts game CPU, `#3AE`, the render thread and the GPU together | The only lever that lowers both limits at once. Measure first, then decide, for example sideline characters only |
| P3 | FXAA off (`861FBA37`) | -1.2 ms GPU | Needs a build |

## 4. Direction

The project is balanced-bound: CPU and GPU sit at about 21 ms each. The CPU work is concentrated in one subsystem
(the engine's draw submission on `#3AE`). The GPU work is bytes (FP16 scene, resolves, full-screen post).

- **CPU:** treat the 0x8244-0x8248 range as a single target. Native code for its per-draw path, plus skipping guest ring writes Renut never reads. That is the only pixel-identical lever that can reach the 5-6 ms needed. Back it with the core-time cleanup, because total CPU runs out at about 50 fps.
- **GPU:** pixel-identical work tops out at about 2-3 ms (resolves, zero-pixel draws). 55-60 in heavy play needs P1, plus P2 if the crowd and sideline costs turn out large.
- **Product:** with swap interval 1 and no VRR, offer "60 with a 30 floor" as a setting until the 90th-percentile frame is under 16.7 ms. A steady 30 looks better than an uneven 42.

## Console results, evening of 2026-12-18 (out/console_tests/README.md has the tables)
- 7_overlap (`rr6_frames_ahead = 2`, `ssasr_handover_pingpong = true`): 43.0 fps against 40.3-42.1 the same day, with
  fewer draws a frame. Froze at play selection after 20 null calls on two guest threads, never seen in any earlier run.
  frames_ahead 2 dropped; pingpong may be tried alone.
- 8_census: only 8246B6C8 repeats its inputs often (71 % of calls with the same arguments and object); the camera
  constants 21 %; the rest 0 % with the object. Remembering per-draw results is worth about 0.5 ms a frame at most:
  dropped as a main direction. The census build drew the 3D scene white: the probe on 82468FA0 gave a
  function Renut hooks a copy its callers inlined, so the hook that puts the camera matrices into the device never ran.

## Correction: what the 0x8244-0x8248 range on #3AE really is (measured 2026-12-18, no console run)
Method: draw-thread samples of the 12-18 profile, per function, set against Renut's 318 hook bindings and the
call graph of the recompiled code (direct calls only; most hot functions are reached through vtables).
- Calls into D3D that Renut hooks (the hook entries plus the guest bodies some still run): 6.4 % of the thread.
- XDK code reached from those hooked calls: 0.8 %. No hot function holds a PM4 packet header constant.
- The remaining ~49 % is the game's own render engine, which happens to be linked between the D3D functions.
  It calls game code (0x836B..., 0x839E...) and calls the hooked D3D API (SetStreamSource, SetIndices, SetTexture,
  Set*Shader, DrawVertices). Examples: 8246A470 material/pass set-up 4.1 %, 82469370 stream binding 3.6 %,
  8246B6C8 shader and texture binding 3.5 %, 82467FD8 camera constants 3.2 %.
- So Renut already discards the ring: KickOff rewinds a scratch block and no hooked call writes packets.
  A host replacement of D3D is worth at most ~1-1.5 ms a frame, mostly already spent in host hooks.
  **The "skip guest ring writes" direction in section 4 is withdrawn.** The ~9-10 ms is game logic that must run:
  it can only get faster per call (better copies), run fewer times (fewer draws) or run on another core.

## Moving Renut's capture off the draw thread (measured 2026-12-18, no console run)
- Renut host code on #3AE is ~24 % of the thread (~4.6 ms a frame). The movable part is the draw-state compare
  (MarkedDelta 2.8 %, CaptureDelta 0.7 %, part of memmove 3.6 %). The native setters (SetTexture 1.5 %,
  SetStreamSource 1.0 %, ...) must stay: the game reads the device state they write.
- The move already exists and has never run on this game: `ssasr_submit_worker` (port 376). The game thread only copies
  the marked chunks; a worker thread does the compare and the delta. Exact by design; the snapshot verify found 0
  differing draws on two other games. Measured there: -0.9 ms on the game thread at 1,200 draws, -1.5 ms at 1,700;
  render thread +0.9 ms. NCAA runs ~1,250 draws a frame, so expect ~0.9 ms.
- Cores 0-2 are ~93 % busy in gameplay; core 3 (stage thread 13 %, part of the mixer) has the most room, so the test
  pins the worker there. Watch the audio: core 3 already needed the kicker priority fix.
- Risk: the render thread already averages 18-19 ms a frame, above the 16.7 ms a 60 fps frame allows. Another
  +0.9 ms there may cancel the gain once the game thread is no longer the limit. The render thread is a 60 fps
  limiter in its own right.
- Test: out/console_tests/10_submit_worker/renut.toml (9_normal plus the two keys).

## Submit-worker result and two corrections (2026-12-18, console run 10)
- `ssasr_submit_worker` on core 3: stable, picture and audio fine, **no fps change** (42.1 against 40.3-42.1 the same
  day with the same settings; inside the baseline range in every GPU bucket).
- Correction: the render thread is ~12 ms a frame on the current PGO build (renut_010-016 and this run), not 18-19 ms.
  The 18-19 ms figures came from the older launches 001-009 in the same log folder. The render thread is not over the
  60 fps budget, and the worker did not add the +0.9 ms seen in the other port.
- What the frame follows: frame minus GPU time is only 3-4 ms in every run; GPU time is 83-87 % of the frame. When
  the GPU is light (under 17 ms) the frame still sits at ~21.7 ms (about 46 fps), so a CPU limit sits close behind.
  Both have to come down; the GPU first, or CPU savings stay invisible in heavy scenes.
