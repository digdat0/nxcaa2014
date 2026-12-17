# NCAA Football 14 on Switch: review and proposal toward 60 fps (2026-12-09)

A review of the current state against the goal of 60 fps in live gameplay (16.7 ms a frame, held through real plays)
at CPU 1020 MHz / GPU 460.8 MHz / memory 1331.2 MHz, under the owner's rules (pixel-identical by default, no lower
resolution, the console decides). Nothing was changed, built, run or committed for this review. Sources: the console
logs in `E:\NXCAA2014LOGS` (mainly `LOGS 12062026-1856`, PGO+LTO release 641240cf, 256 windows with CPU sampling, and
`LOGS 12092026-2109`, NRO 92451038), the release ELF `out\console_symbols\641240cf\renut.elf` (to name sampled
addresses), the generated code in `app/generated`, the renderer and plume sources, and the upstream base's changelog on
GitHub (read, not downloaded into the tree). Scripts used are in the session scratchpad, not in the repo.

## 1. Verdict in short

- **60 fps held through real plays, handheld, at stock clocks, pixel-identical: not reachable on the present evidence.**
  The GPU alone takes about 19.5-21 ms in the lighter gameplay frames and **27-36 ms in the heavier ones**, which are
  the majority of gameplay windows in the 1856 session (111 of 156). The pixel-identical GPU levers found add up to
  about 3-9 ms. On the CPU side the main game thread needs about 18.7 ms a frame, and the three game cores carry about
  66 ms of work a frame against 50 ms available at 60 fps.
- **What looks reachable** with the plan below: 60 fps in menus and in the lighter play views; about 40-48 fps in heavy
  views; and, as a product, a **locked 30 fps with clean pacing** (the frame cap already exists). On a 60 Hz panel with
  no VRR, 36-42 fps judders. A steady 30 can look better than an uneven 40.
- **What would have to change to do better** (§8): a picture setting that halves the bytes of the main scene target
  (7e3 kept in a 32-bit host format instead of RGBA16F; not exact), docked clocks as the target (official clocks, not
  an overclock), and letting game work use core 3. Each is the owner's decision.
- One measurement could change this verdict: the **docked / clock comparison** in §4. If the GPU turns out to be
  bound by a fixed cost that is removable (not by bandwidth or shading), the GPU gap shrinks. If a heavy-frame cause
  turns out to be the renderer's own doing (§3.1, item G5), the heavy frames could come down toward the light ones.

## 2. Claims checked

| Earlier claim | Finding | How checked |
|---|---|---|
| "Gameplay is GPU-bound" (notes, progress) | **Partly.** In windows where the game thread does not wait (wait < 20 ms/s), GPU is a steady ~19.5 ms while frames take 25-28 ms: the GPU idles ~6 ms a frame and the CPU side sets the frame. In windows with waits, many GPU frames take 29-37 ms and the GPU sets the frame. The handoff's correction (2.2) holds and is sharpened here | `[renut]` 10 s lines, `frame pacing's bins` (GPU per-frame histogram), waits census; 2109 and 1856 |
| GPU time per frame is one number (mean ~23-26 ms) | **It is two populations.** GPU frames are bimodal: ~19-20 ms and ~30-36 ms. The GPU profile shows the slow frames are real work (scene draws +3.6-5.0 ms, colour resolves +0.7-0.9, 640x360 passes +0.6-0.75; present and fixed passes unchanged), so not a timer artifact | bins split at 27.5 ms; `GPU profile:` blocks matched to windows (2109: 17 vs 19 windows; 1856: 45 vs 111) |
| 861FBA37 "looks texture-rate bound" | **Not established; bandwidth is likelier for the whole GPU frame.** Resolves cost ~0.75-0.85 ns/px for an RGBA16F copy (16 bytes/px), i.e. ~19-21 GB/s, the LPDDR4 peak at 1331 MHz. A plain blended full-screen pass is ~0.7 ns/px (same bytes). The old overclocked log (12042026-1516: GPU 921.6, memory 1600) has GPU frames of ~17-18 ms against ~19.5 at 460.8: double the core clock, about the 20 % memory step in time. Different builds, not controlled | per-pixel costs from the logs; bins of 1516 |
| Thread `#1` is "draws / D3D submission", `#2` "unknown game work" | **Confirmed and named.** `XT@82FFA450#282` calls `D3DDevice_Swap_hook`: it is the game's render-submit thread. 59.6 % of its samples are guest code in 0x82440000-0x824B0000 (the engine's device layer over D3D: per-draw state flush `sub_82469110`, matrix concatenation `sub_82467FD8`, `sub_8246B6C8`, `sub_8246E558`, ...), 13.8 % Renut's game-side recording, 4.3 % memcpy/memset. `#201` is 94 % other guest code (game simulation) | samples of 194 gameplay windows of 1856, symbolised with the 641240cf ELF |
| "85 ms of core time a frame" | Refined: at ~36 fps, cores 0-2 carry ~66 ms a frame (process 300 %, core 3 40 % idle). Cores 0-2 are ~80 % busy, not saturated: idle time with work pending means the frame is set by a **dependency chain**, not by raw throughput alone | `system core 3: idle`, per-thread CPU |
| The game thread "almost never waits for the renderer" in light windows | Confirmed from the CPU side too: `#282` spends 9.4 % of wall time in Swap's frames-ahead wait and 1.3 % in `QueueRunCommandBuffer`, averaged over all windows | wait stacks per thread |
| Render thread higher in the newer run (11.5 vs 14.9 ms) | Per draw: **10.5 us (1856) vs 12.8 us (2109)**, at similar draws a frame. The 2109 NRO came from `app/out/switch-pgo-use` (Dec 9) with the profile trained on older `draw.cpp`. The Dec 9 build log was not kept, so the "coverage mismatch" explanation is likely but not proven | `[renut]` lines; NRO dates and sizes |
| The game was a 30 fps game on the 360 (assumption to check) | **Not locked to 30.** The game's device creation (`sub_826FC2D0`) stores `PresentationInterval = 1` (offset 0x34 of its present parameters). The port's `SynchronizeToPresentationInterval` hook ignores the interval. What the 360 actually achieved is not known; reviews mention post-whistle hiccups | generated code of `sub_826FC2D0` |
| Machine copies did not help the two heaviest threads | Consistent with the above: `#282` is the engine device layer plus Renut; `#201` is flat (top function 3.5 %) | — |

New findings not in the handoff:

- **Guest polling waits on the critical threads.** `sub_82A21FC0` is one poll step of a wait loop: it calls a
  predicate through a pointer, and if it is false it sleeps or runs `db16cyc`, which goes to `MaybeYield` (port 144).
  After 16 quick yields that becomes 100 us sleeps (`switch_yield_backoff`). `#282` sits there 8.4 % of wall time and
  `#201` 15.5 %. `#201` also waits 11.1 % in `sub_83080C80`. Callers include `sub_82488530` (engine render layer) and
  `sub_82A25718` (job system). A 100 us sleep per poll adds latency each time the awaited event arrives while the
  waiter sleeps.
- **The render thread waits on GPU fences 28 % of its wall time** (`_nvFenceEventWaitCommon`) and is idle 27 %. It is
  not the frame's limit, but it runs on core 1 at priority 0x2C, above the game threads (0x3B). Every ms it uses is a
  ms taken from game threads on that core.
- **Audio-side threads outrank the game threads on cores 0-2**: the XMA decoder runs at 0x2B, floating on 0x7, about
  12 % of a core; the mixer `#FE8` runs at 0x3A, about 36 %. Together that is ~0.5 core of real-time work that does
  not grow with fps.
- **`#282` and `#201` stay at ~65 % and ~55 % CPU at every frame rate** (28 to 44 fps bins). Their ms per frame falls
  as fps rises. Two readings fit: scenes that run faster are cheaper, or part of their work is per second
  (a fixed-rate simulation tick, polling). Which one is true decides the CPU budget at 60 fps (§4, M2).
- **The main scene target is the 360's 32-bit 7e3 (`2_10_10_10_FLOAT`) stored as 64-bit RGBA16F** (host format 10).
  The 360 kept it in EDRAM at 32 bpp. On the Switch every write, blend, resolve and post read of the scene moves twice
  the bytes. Depth is D24S8 to host D24S8 (32-bit): fine.
- **The port is 269 base ports behind upstream** (local base and port at port 393; upstream at port 662 on
  2026-12-09), including three render-thread rounds that were measured on the console (§6).

## 3. Where a frame's time goes

### 3.1 GPU (handheld, from `GPU profile:` blocks)

| Pass | light frames (2109 / 1856) | heavy frames (2109 / 1856) |
|---|---|---|
| Draws into 1280x720 colour+depth (scene plus post passes with depth bound) | 14.4 / 14.7 | 18.0 / 19.8 |
| Colour resolves (copies) | 2.6 / 2.5 | 3.3 / 3.5 |
| 640x360 colour | 0.9 / 0.8 | 1.5 / 1.6 |
| 320x180 colour | 0.7 / 0.7 | 0.8 / 0.8 |
| 1280x720 colour only | 0.7 / 0.7 | 0.6 / 0.6 |
| Depth resolves | 0.5 / 0.5 | 0.4 / 0.4 |
| Present and overlays | 0.5 / 0.5 | 0.5 / 0.5 |
| **Total** | **21.1 / 21.3** | **27.1 / 29.1** |

(The profile's own windows average whole 10 s blocks; the frame histogram puts the heavy population itself at 30-36
ms.) About 1,250 draws and ~5.8-7.7 M pixels shaded a frame. Per frame on deko3d: ~500 pipeline binds, ~35 fragment
barriers, ~12 full barriers, ~4 image copies, ~480 KB of float constants and ~100 KB of shared constants pushed.

What limits the GPU: **probably memory bandwidth**, with front-end (per-draw) cost second (see §2). The scene pass at
~2.5 ns/px is three times a copy. That is too slow to be colour and depth bytes alone. Vertex work and per-draw cost
in the ~1,000 near-zero-pixel draws (the notes' ~4.2 ms) probably make up the rest. Not yet separated.

### 3.2 CPU (1856, 194 gameplay windows, mean 36.3 fps, 27.5 ms a frame)

| Thread (cores) | CPU % of a core | ms a frame | Waiting (wall %) | What |
|---|---|---|---|---|
| `#282` render-submit (0-2) | 67.6 | 18.6 | 25.4: Swap 9.4, poll `sub_82A21FC0` 8.4, cmd buffer 1.3, rest | engine device layer 60 %, Renut 14 %, memcpy 4 % |
| `#201` simulation (0-2) | 56.1 | 15.5 | 35.7: poll 15.5, `sub_83080C80` 11.1, sleeps | flat guest code |
| `#C04` x4 workers (0-2) | 52.8 together | 14.6 | ~80 each, in `XObject::Wait` | job workers |
| Render thread (core 1, 0x2C) | 47.2 | 13.0 | 56: GPU fences 28, no work 27 | Renut |
| `#FE8` mixer (0-2, 0x3A) | 36.1 | (real time) | 63 | audio mix |
| XMA decoder (0-2, 0x2B) | 12.4 | (real time) | 89 | XMA |
| Core 3 | 60 % used | | | XAudio, record worker (10 %), warm worker, audout |

Per frame, the critical path is `#282`: 18.6 ms of CPU plus ~2.3 ms of polling and ~2 ms runnable but not running.
The Swap wait (~2.6 ms average) is slack in light windows and GPU back-pressure in heavy ones.

### 3.3 Unknowns, and the cheapest measurement for each

| # | Unknown | Cheapest measurement | Cost |
|---|---|---|---|
| M1 | Is the GPU bound by bandwidth, shading, or per-draw cost? | Same NRO, same session: handheld then **docked** (GPU 768 / memory 1600, official clocks), several plays each. GPU time falls ~17 %: bandwidth. Falls ~40 %: shading / front-end. Optionally a user-side clock sweep (core vs memory) as a diagnostic only | no build |
| M2 | Is `#201` (and part of `#282`) per frame or per second? | In-run, toggle the existing game-menu **frame cap 30 / Off** several times in live play and compare each thread's CPU % (`rex_profile.log`). Unchanged CPU % at the cap: per second | no build |
| M3 | Does Maxwell tiled caching help this bandwidth-heavy frame? | `sasrt_gpu_tiled_cache` in-run A/B (A/B 102); judge by fps and frame time, not per-pass times (binning moves work past timestamps) | no build, if the key is in the NRO (it is in the sources) |
| M4 | Is the polling latency on the critical path? | toml A/B of `switch_yield_backoff_us` (100 to 20) and `switch_yield_spin` (they are read at every call) | no build |
| M5 | What makes the heavy GPU frames heavy? | Split the GPU profile by frame population (heavy/light) and log draws, pixels and passes of each. If the extra is a pass drawn twice or something Renut adds, it may be removable | small build |
| M6 | How much of the render-thread rise is the stale PGO profile? | ABBA in one session: NRO 641240cf vs 92451038, render-thread µs per draw | no build |
| M7 | Does guest D3D code write ring packets nobody reads? | Count, in the device-layer functions `#282` runs, the stores into the guest ring (the original runs after the `GpuSetShaderConstants` hook, for example) | code reading |

## 4. Approaches

Gains are ms a frame at the frame's limit (light / heavy frame where it differs). "Proof" is the earliest cheap way to
confirm or kill the idea.

### GPU

| ID | Approach | Mechanism | Evidence | Gain | Sure | Effort | Risk | Proof |
|---|---|---|---|---|---|---|---|---|
| G1 | **Tiled cache on** | Maxwell binning keeps render-target tiles in L2: less DRAM traffic for overdraw and blending | bandwidth signs (§2); tw2de_nx (RGBA16F, bandwidth-bound) GPU 40.4 to ~36 ms; vivapinata slower (+4 ms) | -4 to +4 | low | key exists | none to pixels (ordering kept per pixel), perf only | M3 |
| G2 | **Remove resolve copies the next draw overwrites** | finish the full-screen take: accept the post chain's 3-vertex covering triangles (the console showed 0 taken because only rectangle/quad lists pass), or take upstream's ping-pong (port 394, `ssasr_handover_pingpong`) and dirty-rect resolves (port 462, on upstream) | ~9 forced copies a frame (2,932 / 10 s "drawn after all for a draw writing the target"); resolves 2.5-3.5 ms; a copy runs at the bandwidth floor | 1.5-2.5 | medium | days | exact if coverage is proven by the existing corner/pass-through checks | `[take]` counters plus resolve ms in one in-run A/B |
| G3 | **Per-draw GPU cost** | fewer full barriers (whole-pipeline drains), fewer pipeline binds, smaller pushed constant ranges | ~12 full + ~35 fragment barriers, ~500 binds a frame; ~1,000 near-zero-pixel draws ~4 ms | 0.5-2 | low | days-weeks | exact if each barrier dropped is proven unneeded | `diagBarriers` census, then one barrier class at a time by A/B |
| G4 | **(Picture setting) 7e3 scene in R11G11B10F** | halves bytes of the scene target, its resolves and its post reads | 7e3 to RGBA16F now; option `renut_format_7e3_rg11b10` is already in this tree (`render/format.cpp`, sasrt-nx port 75, "NOT exact") | 2-5 (if bandwidth-bound) | low-medium | small | **changes the picture**: 6/6/5-bit mantissas, no alpha. Owner's decision | M1 first; then an A/B with screenshots |
| G5 | **Find the heavy-frame extra** | if the +4-5 ms scene and doubled 640x360 work is a renderer artefact (a replay drawn twice, a pass not skipped), remove it | the heavy population is common and its extra is concentrated in two pass kinds | 0 to 8 (heavy) | unknown | M5 first | depends on cause | M5 |

### CPU

| ID | Approach | Mechanism | Evidence | Gain | Sure | Effort | Risk | Proof |
|---|---|---|---|---|---|---|---|---|
| C1 | **Rebase on upstream (port 662)** | three console-measured render-thread rounds (ports 570-574: about -6.5 % a draw and ~2 ms of waits a frame on PGR4; 639-656; 658-662), kernel waits on Horizon primitives (400-404, off, per-game census), merged loads (438), tail calls (469), dirty-rect resolves (462), ping-pong (394), audited SDK fixes | changelog; this game's render thread is 13-16 ms a frame on core 1 above the game threads | render thread -2 to -4; to the frame via core 1 capacity: -1 to -3 | medium | 1-2 weeks (269 ports; NCAA hooks and fixes re-applied; full post-codegen; PGO again) | regression risk on the game's fixes (list in the handoff, 4); mitigated by the rebasing prompt and the existing checks | PC check of every NCAA fix, then a console ABBA against the current release |
| C2 | **PGO trained again on the current sources** | every hot function back on profile | 10.5 vs 12.8 us a draw | render thread -1.5 to -3 | medium | 1 training run plus a 40-70 min LTO link | none | M6, then the new release vs old |
| C3 | **Native engine device layer** ("move the hook boundary up") | write host versions of the engine's per-draw path on `#282` (state flush `sub_82469110`/`824691B0`, matrix concat `sub_82467FD8`, `sub_8246B6C8`, `sub_8246E558`, `sub_8246A470`, `sub_82469370` ...). Later possibly feed Renut's records from engine state directly, skipping the guest D3D device emulation that Renut then re-derives | 60 % of the critical thread is this range; the top ~12 functions are ~30 % of it; `hand.txt` is empty | -3 to -6 on the critical path | medium | weeks | correctness: mitigated by the guard and every-call verify tools | one function at a time: guard build on PC, then console `#282` ms per frame |
| C4 | **Event-driven waits instead of polls** | replace the `sub_82A21FC0` loop (and `sub_83080C80` if it polls) with an address wait that the producer signals, or at least tune the backoff | 8.4 % (`#282`) and 15.5 % (`#201`) of wall time polling, 100 us sleeps | -0.5 to -2 on the critical path | low-medium | M4: none; native wait: days | low (same predicate); a missed wake must time out | M4 |
| C5 | **Mixer native** (`sub_82BDD508`, drafted) | NEON mix without per-store card bookkeeping | 22-32 % of the mixer thread, ~3 ms a frame equivalent | -1 to -1.5 of cores 0-2 capacity | high | days | low (exact by verify) | guard compare, console mixer CPU % |
| C6 | **Remove ring writes nobody reads** | skip the original after the engine-constant hooks when its only effect is guest ring packets | M7 | 0-1 | low | small | low if the ring pointer is not read elsewhere | M7, then the PC guard |
| C7 | **(Rule change) game-side scheduling** | audio mixer and XMA decoder to core 3 (40 % idle); the render-submit thread kept off the core the render thread owns | ~0.5 core of real-time work competes with game threads on cores 0-2 | -2 to -4 of contention on the critical path | medium | small | none to pixels; touches the "do not just move work" rule | in-run A/B of the affinity keys |

## 5. Do the gains add up to 16.7 ms?

Light play frames now: frame ~26-27 ms, GPU ~19.5-21, critical thread `#282` ~18.6 ms CPU plus ~4 ms waits/contention.

| Limit | Now | Pixel-identical, likely (G1-G3, C1-C6) | With picture setting and rule changes (G4, C7) | 60 fps needs |
|---|---|---|---|---|
| GPU, light frames | 20-21 | 15-18 | 12-15 | <= 16 |
| GPU, heavy frames | 27-36 | 22-30 | 18-26 | <= 16 |
| `#282` critical path | ~22 (CPU + waits) | 15-18 | 13-16 | <= 15 |
| Cores 0-2 work a frame (at 60 fps rates) | ~66 ms vs 50 available | 52-58 vs 50 | 46-52 vs ~58 (core 3 takes audio) | <= ~45 of 50 |

- **Light play views**: 60 is possible only at the optimistic end of every item, and only if M2 shows that part of
  `#201` is per second. Realistic: 45-55 fps.
- **Heavy play views**: not reachable pixel-identical unless G5 finds the heavy extra to be removable. Realistic: 35-45.
- So **60 fps held through real plays does not add up** under the current rules. The numbers are ranges because
  M1-M5 have not been run. M1 and M5 are the two that could move the GPU line by several ms either way.

## 6. The upstream base: review and rebase

Upstream `ChanseyIsTheBest/renut_nx_ultimate_base` is at port 662 (commit 4e6a2970, 2026-12-09). This tree and the
local base copy stop at port 393, plus the predictor tools of ports 509-510. Items that bear on this game's limits:

| Ports | What | Relevance here |
|---|---|---|
| 570-574, 639-656, 658-662 | pgr4-nx's three render-thread rounds, exact, console-measured by in-run A/B, slower items off | the render thread is 13-16 ms on core 1, above the game threads: direct capacity gain for `#282` |
| 394 | the post chain's ping-pong (off) | G2: the copies this game's post chain forces |
| 462 | dirty-rect colour resolves (on), scan-out from the target's rows (on) | G2: resolves 2.5-3.5 ms |
| 400-404, 483 | Horizon address-wait kernel waits, critical sections, fast mutant, exact PulseEvent (off, census first) | C4: the game's polling and waits |
| 438, 469 | merged loads in copies, guaranteed tail calls | small guest-CPU gains |
| 600, 611 | per-draw features that act on few games, with a census tool to turn them off | render thread per-draw cost |
| 591 | a shader compile borrows priority only from a drawing thread | hitches |
| 579-589 | ReXGlue v0.13 SDK fixes (audited) | correctness |
| 612-623 | shaders multiply as the Xenos does (FMZ, no cost); DKSH tag bnx7 | **changes pixels** compared with today's build (toward the 360): treat as a picture decision; the cache and installer's uam must follow |
| 521, 533-535, 569 | uam fixes, integer textures exact: DKSH tag bnx5/bnx6, shader package remade | rebuild of cache and installer translator |

**Recommendation: rebase, as stage 2 of the plan, not cherry-pick.** The render-thread rounds rewrite much of
`render/draw.cpp` (21,000 lines), which also carries this game's changes. Picking them one at a time would be harder
than re-applying this port's own changes. Those are listable (the handoff's section 4 and 51 commits). Keep picture-changing
upstream defaults (612's FMZ in particular) off unless the owner agrees, and re-check every NCAA fix after the rebase.

## 7. Plan

Each stage needs the owner's approval before it starts. Console runs are the owner's, one at a time.

**Stage 0: measurements (no code change, current release NRO; ~2 console sessions).**
M1 (handheld then docked, same plays), M2 (frame cap 30/Off in-run), M3 (tiled cache A/B), M4 (backoff keys A/B),
M6 (ABBA 641240cf vs 92451038). Reaches: the GPU's limit named, the per-frame vs per-second CPU split, two possible
free wins judged.
*Change course if:* M1 says shading/front-end-bound → G3 moves up, G4 drops. M2 says `#201` is per frame → the
cores 0-2 line in §5 is final, and the target should be set at a locked 30 or ~45. M3 gains ≥ 2 ms → keep it on
and re-run M1.

**Stage 1: cheap exact wins on the current tree (~1 week).** G2 (accept the covering triangle lists in the take,
with its checks), C5 (mixer native), C6 if M7 finds ring writes, M5 instrumentation. Reaches: GPU light frames
about -2 ms, cores 0-2 about -1.5 ms. *Change course if:* M5 shows the heavy extra comes from the renderer → G5
becomes first priority.

**Stage 2: rebase onto upstream 662, then PGO again (~1-2 weeks).** C1 and C2 together (one training run after the
rebase). Reaches: render thread -3 to -6 ms. *Check:* every fix of the handoff's list on PC and console. *Change
course if:* the rebased render thread gains less than 1.5 ms per frame on the console. In that case stop chasing the
render thread and put the time into C3.

**Stage 3: the critical thread (weeks).** C3 one function at a time by sample share, with guard builds. C4 as
native waits if M4 showed latency. Reaches: `#282` ≤ 15 ms. *Change course if:* the first three natives give less
than 1 ms together. In that case the engine layer's cost is spread too thin for natives, and the realistic target
is ~45 fps.

**Stage 4: the owner's decisions**, with Stages 0-3 numbers: G4 (7e3 in 32 bits, picture setting), C7 (core 3 for
audio), docked clocks as the 60 fps target, and the frame cap default (locked 30 vs uncapped).

## 8. If 60 fps cannot be reached within the rules

On the present evidence, it cannot. Here is why, shortly. In handheld the GPU spends 20-21 ms on light frames and
27-36 ms on heavy ones. It looks bandwidth-bound. The pixel-identical levers are worth about 3-9 ms of that. On the
CPU, the three game cores have about two thirds of the work a frame that 60 fps would need them to finish, and the
main thread alone is above budget.

What can be reached: 60 in menus and light views, about 40-48 in heavy views, or a locked 30 with clean pacing.

Rules that would have to change to do better, in order of effect:

1. **Picture**: allow the 7e3 scene in a 32-bit host format (G4, not exact). Possibly further labelled approximations
   in the post chain.
2. **Clocks / mode**: accept docked clocks (GPU 768, memory 1600; official, not an overclock) as the 60 fps target,
   with handheld at a locked 30.
3. **Cores**: allow real-time audio work on core 3 (C7), which frees about half a core on cores 0-2.
4. **Target**: "60 where the scene allows, locked 30 otherwise" as a setting, since without VRR an unlocked 36-48
   judders.
