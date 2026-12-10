# NCAA Football 14 on the Switch: an architecture for 60 fps

2026-12-10. This plan follows `docs/REVIEW-60FPS.md` (on master). Under the owner's new instruction, only two rules
still hold: no clock changes, and no lower resolution. Picture-changing options are allowed, and so is moving work
between threads and cores. Everything below is written for the `ultimate` branch, which is the port rebased onto the
ultimate base at port 662 (`docs/ultimate-sync.md`).

**Corrections (2026-12-10, `docs/EVALUATION-662.md`):** E2's post ping-pong and A5's
`switch_yield_wake_on_progress` do nothing for this game as they are, and core 2 also holds the ring cleaner.

## 1. The machine and the frame

The console has four Cortex-A57 cores at 1020 MHz. Cores 0-2 belong to the game. Core 3 is the system core, and this
port may use it because the forwarder's NPDM grants 0xF. The GPU is a Maxwell GM20B at 460.8 MHz, sharing about
21 GB/s of LPDDR4 with the CPU. A 60 fps frame is 16.7 ms on every lane at once.

The game runs a four-stage pipeline. Each stage must fit in 16.7 ms, and at 60 fps the CPU stages must also fit on
the cores *together*.

| Lane | Thread (console run 1856, 36.3 fps, 255 windows) | CPU of a core | ms a frame now | Budget at 60 |
|---|---|---|---|---|
| Simulation | `XT@82FFA450#201`, 0x3B, cores 0-2 | 54 % | 15.0 (per frame) or fixed per second (unknown, M2) | <= 14 |
| Render submission | `XT@82FFA450#282` (calls Swap), 0x3B, cores 0-2 | 65 % | 18.1 | <= 14 |
| Renut render thread | host, 0x2C, core 1 | 42 % | 11.7 (10.5 us a draw; 12.8 us in the 2109 build, stale PGO) | <= 13 |
| GPU | | | light 19.5-21, heavy 27-36 | <= 15.5 |
| Audio | `XT@82FFA450#FE8`, 0x3A, cores 0-2 | 37 % | per second | anywhere off the critical cores |
| Job workers | 3 x `XT@82FFA450#C04`, 0x3B, cores 0-2 | 3 x 13 % | per frame (likely) | fill gaps |
| XMA decoder | host, 0x2B, cores 0-2 | 10 % | per second | core 3 |
| Command stage, helpers | host, 0x2E / 0x2F, core 3 | 9 % + 2 % | | core 3 |

What the table shows:

- **Cores 0-2 carry about 260 % of their 300 %, and core 3 is 55-59 % idle.** The audio thread runs at 0x3A, which
  is above the game threads' 0x3B, so it preempts both main threads on whichever core they hold. So do the XMA
  decoder (0x2B) and the 0x2C host threads.
- **At 60 fps the two main threads alone need about 1.7 cores, and the render thread needs 0.7.** That leaves about
  0.6 of a core on cores 0-2 for the job workers. Everything else has to go to core 3 or stop running. Placement
  alone cannot do it: the work itself has to shrink.
- **Every lane is at or above its budget today.** No single change reaches 60 fps; the plan needs all of them.

## 2. The target layout

| Core | Runs | Priority | How |
|---|---|---|---|
| 0 | Simulation `#201`, alone | 0x3B | `switch_thread_cores = "XT@82FFA450#201=0x1,..."` |
| 2 | Render submission `#282`, alone | 0x3B | `...XT@82FFA450#282=0x4,...` |
| 1 | Renut render thread | 0x2C | already pinned |
| 0-2 | Job workers `#C04`, `#C68`, `#D97` | 0x3C (below the main threads) | `switch_thread_priorities` |
| 3 | Audio `#FE8`, XMA decoder, command stage, warm helper, pipeline compiles | as now | `...XT@82FFA450#FE8=0x8`, `banjo_system_core_xma = true` |

**Correction (2026-12-10): the settings cannot do this placement.** The `#xxx` suffixes are not stable: they are the
first digits of a host address, cut off by the Switch's 15-character thread names, and the 1856, 1928 and 2109 logs
all show different ones. The simulation, render submission, audio and job threads all start at `82FFA450`, so
`switch_thread_cores` / `switch_thread_priorities` can only move them together. Placing them one by one needs a build
that names each thread by its role (for example by what its start context points to). Only `banjo_system_core_xma`
works from the toml today.

Why this is a rule change: until now the port followed "remove work, do not move it". Moving work is now allowed, so
placement comes first. It costs nothing and makes every later measurement cleaner, because the main threads stop
being preempted.

## 3. Changes by lane

Each entry gives the mechanism, then the evidence, then the expected gain, then the proof. Gains are ms a frame at
60 fps, on the console.

### Lane A: render submission `#282` (18.1 ms, needs <= 14)

Its samples: 60 % guest code at 0x8244-0x824B (the engine's own per-draw layer above D3D), 14 % Renut recording,
4 % memcpy. Its waits: Swap 9.4 %, polling `sub_82A21FC0` 8.4 %.

- **A1. Native code for the engine's per-draw layer.**
  - Mechanism: replace the hottest guest functions of 0x8244-0x824B with hand-written NEON functions. The base's
    hand-native framework does this: a guard compares every register against the generated copy, and an A/B target
    turns them off. The candidates found so far are `sub_82467FD8` (4x4 matrix multiplies via VMX128
    `vmsum4fp128`) and `sub_82469110` (a 64-bit dirty mask over 44 constant slots calling `sub_82494DB0` /
    `sub_824691B0`). In generated code, each `vmsum4fp128` is a SIMDe `dp_ps`, which takes several NEON instructions
    plus the byte-reversed vector layout. A native 4x4 multiply is 16 `fmla`.
  - Gain: 3-5 ms if the top 20-30 functions hold most of the 60 %. Confidence medium; the function profile (M5)
    decides it.
  - Proof: a guard run with 0 differences, then an in-run A/B of the natives.
- **A2. A fresh PGO + LTO profile for the rebased build.**
  - Evidence: the render thread's cost a draw went from 10.5 to 12.8 µs when the profile no longer matched
    `draw.cpp`. Every thread's code is in that profile.
  - Gain: 1-2 ms on `#282`, 1.5-2.5 ms on the render thread. Confidence high. The rebase invalidates the old profile
    anyway.
- **A3. The base's render-thread rounds and recording forms (ports 570-578, 639-656, 658-662).** These are already
  merged and cut Renut's recording share. Gain: 0.5-1 ms. Proof: ABBA of the rebased build against 2109.
- **A4. Store cards only where Renut reads them.**
  - Mechanism: every generated store also marks a card. The base's `REX_CARD_VIEWS_ONLY` form (`tools/store_cards.py`)
    marks only the pages Renut reads (0xA0000000 and up, 0x7F000000-0x7FFFFFFF) and writes a card only when it is not
    already zero. Port 655's card groups ride on it, and they need the generated tree made again (stage 1).
  - Gain: 0.3-1 ms across all threads. Confidence medium.
- **A5. Event-driven waits instead of polling (also helps lane B).**
  - Mechanism: `sub_82A21FC0` evaluates a predicate through `ctr`, then sleeps (`sub_82B6DE70`) and spins
    (`db16cyc` -> `MaybeYield`). After 16 quick yields within 20 µs it sleeps 100 µs, so every wake can come up to
    100 µs late, several times a frame.
  - First, the keys that exist: `switch_yield_backoff_exempt` for `#201` and `#282`, and a smaller `switch_yield_backoff_us`.
  - Then the real fix: log the `ctr` targets once (M4), and replace the poll with a host wait keyed on what the
    predicate reads. A GPU fence would be signalled where Renut writes the fence word; a guest flag would get a futex
    on its address.
  - Gain: 0.5-2 ms of critical-path latency per main thread. Confidence medium.

### Lane B: simulation `#201` (15.0 ms, or fixed per second)

Its samples: 94 % guest code outside the per-draw layer. Its waits: polling 15.5 %, `__imp__sub_83080C80` 11.1 %.

- B1 = A2 + A4 + A5 on this thread.
- **B2. Native code for its top functions** (animation, physics, crowd), the same method as A1, chosen by M5.
- **M2 decides how much of this lane is needed.** If its CPU stays flat as frames a second rise (it did from 28 to
  44 fps in 1856), it runs a fixed-rate tick, and at 60 fps it costs no more than it does now: about 9 ms a frame
  at 54 % of a core.

### Lane C: Renut render thread (11.7 ms now, <= 13 at 60)

- A2 and A3 cover most of it.
- **C1. Fewer pipeline binds.** There are about 500 a frame. Find which state changes force a new pipeline, and move
  them into dynamic state where deko3d allows it (blend constants, stencil reference, depth bias), so fewer pipeline
  objects are bound.
- **C2. Command recording split across two threads.** deko3d command buffers record independently. Record the second
  half of a frame's draws on a helper on core 3, and submit the two lists in order. Moving this work is now allowed.
  Gain: up to 30 % of the thread, at the cost of core-3 time. Do this only if the render thread becomes the limit
  after A2/A3.

### Lane D: audio and the system core

- D1 = the target layout above. Move audio and XMA to core 3 (`system_core_duty_cap_pct` if sound breaks up). Gain:
  0.47 of a core taken off cores 0-2, about 2-4 ms of preemption removed from the main threads. Confidence high.
- **D2. Native code for the audio thread's mixer loops** if core 3 gets crowded. It is 37 % of a core, which is a lot
  for mixing. The method is the same as A1.

### Lane E: GPU (light 21 ms, heavy 27-36 ms; needs <= 15.5)

| Pass (2109 GPU profile) | Light | Heavy |
|---|---|---|
| Scene (`7e3` target as RGBA16F) | 14.4 | 18.0 |
| Resolves | 2.6 | 3.3 |
| 640x360 passes | 0.9 | 1.5 |
| The rest (post, present, fixed) | 3.2 | 4.3 |
| Total | 21.1 | 27.1 |

The GPU looks bandwidth-limited. Resolves copy at about 20 GB/s, and the old log at twice the GPU clock showed little
change.

- **E1. A 32-bit scene target (picture setting, labelled; `renut_format_7e3_rg11b10` already exists).**
  - Mechanism: the 360 stores the 7e3 scene in 32 bits; the port stores it in 64. R11G11B10F halves every scene
    write, blend, resolve and post read.
  - Picture: 6/6/5-bit mantissas against 7e3's 7, and no 2-bit alpha. The game's use of that alpha has to be
    checked, by listing the draws that read the target's alpha from a resolve.
  - Gain: 3-6 ms heavy, 2-4 ms light. Confidence medium-high.
  - Proof: an in-run A/B (the key is init-only, so ABBA with two tomls), then a RenderDoc comparison of the picture.
- **E2. Fewer resolves.**
  - Mechanism: the merged ports 394 (post ping-pong), 462 (dirty-rect resolves) and 466 (hardened colour hand-over)
    skip copies whose bytes nobody reads or that the next draw overwrites. They come with the rebase, and their keys
    are checked per the rebasing prompt.
  - Gain: 1-2.5 ms. Confidence medium.
- **E3. Maxwell's tiled cache** (`sasrt_gpu_tiled_cache`, A/B 102). It helps games with overdraw (tw2de) and hurts
  others (vivapinata), so it needs an in-run A/B. Gain: 0-2 ms.
- **E4. Half-precision post shaders (picture setting, labelled).** GM20B runs FP16 at twice the FP32 rate. Mark the
  post chain's and the 640x360 passes' arithmetic `mediump`, in the shader translator, per shader hash, with a list
  like the A/B diag lists. Gain: 0.5-1.5 ms. Confidence low-medium, because these passes may be bandwidth-limited too.
- **E5. Early-Z kept.**
  - Mechanism: the translated shaders `discard` for alpha test or kill. Where alpha test is off and the shader has no
    kill, the variant should carry no `discard`, so early-Z stays on. Check the crowd and field draws in the heavy
    windows first.
  - Measurement: the diag targets 400-413 already skip shaders by hash and give each one's ceiling.
  - Gain: unknown until M6.
- **E6. The FMZ multiply (port 612, `renut_deko3d_uam_mul_zero_wins`).** It costs no instructions, and it is what the
  360 does. It is a correctness change that may also stop NaN-driven extra work. It needs the DKSH cache made again
  (tag bnx7).

## 4. Whether it adds up

| Lane | Now | Changes | Expected at 60 | Fits? |
|---|---|---|---|---|
| `#282` | 18.1 | A1 3-5, A2 1-2, A3 0.5-1, A4 0.3-1, A5 0.5-2, D1 removes preemption | 8-13 | yes, if A1 lands |
| `#201` | 15.0 or fixed-rate | A2, A4, A5, B2 | 9-13 | likely |
| Render thread | 11.7 (12.8 stale PGO) | A2, A3, C1 | 8-11 | yes |
| Cores 0-2 total | 260 % at 36 fps | D1 removes 47 %; A/B/C cut the rest | about 240 % at 60 | tight; yes with workers at 0x3C |
| GPU light | 21.1 | E1 2-4, E2 1-2, E3 0-2, E4 0.5-1 | 12-17.5 | yes |
| GPU heavy | 27.1 (up to 36) | E1 3-6, E2 1-2.5, E3 0-2, E4 0.5-1.5, E5 ? | 15-22.5 | only at the good end |

The CPU side can reach 60 fps. The heavy GPU frames are the hard part. With E1-E4 landing well they come to about
15-17 ms; at the poor end they stay near 20 ms (50 fps). E5 and the per-shader ceilings (M6) decide that range.
Without E1, which changes the picture, the heavy frames do not reach 60 at these clocks.

## 5. Measurements (the owner has agreed to more logs)

| # | Question | How (cheapest) | Needs |
|---|---|---|---|
| M1 | Is the simulation tick per frame or per second? | frame cap 30 / Off from the game menu in one play | current NRO |
| M2 | Does placement remove the preemption? | `banjo_system_core_xma` from the toml now; the other threads after they are named by role | build |
| M3 | Polling latency | `switch_yield_backoff_us`, ABBA | current NRO |
| M4 | What `sub_82A21FC0` waits on | one log line of the `ctr` targets (a mid-asm hook) | build |
| M5 | Top guest functions of `#282`, `#201`, `#FE8` | a console profile with the ELF; map `pc image+0x...` to `sub_` names (`tools/generated_code_census.py`) | rebased NRO + ELF |
| M6 | Each heavy shader's GPU cost | diag targets 400-413 held from the game menu in a heavy view, plus `renut_gpu_profile` | current NRO |
| M7 | E1's cost and picture | `renut_format_7e3_rg11b10` on/off, ABBA, plus captures | rebased NRO |

M1, M3, M6 and the XMA part of M2 need no build. They can run on the 2109 NRO with toml changes only, and they decide stage 2
before the rebased build is ready.

## 6. Order of work

1. **Foundation (now).** The rebase is merged on `ultimate` (6f95d61b). Next:
   - make the generated tree again (port 655's card groups) and run post_codegen in full;
   - make the shader package and the DKSH cache again (bnx7, ports 461 and 612);
   - PC build, then PC verify (0 differences), then a Ryujinx smoke test to gameplay (with the owner's word; this PC
     has crashed in Ryujinx before);
   - an instrumented build, then the owner's PGO console session, then PGO + LTO.

   Target: the same picture as 2109, the render thread at 10 µs a draw or less, 38-44 fps.
2. **Placement (needs the role names; only XMA is toml only).** M1, M2, M3 on the current NRO, then on the rebased one. Target: no preemption of
   `#201` / `#282` in the profile, +3-6 fps.
3. **Waits.** M4, then the event wait (A5). Target: polling under 2 % on both main threads.
4. **CPU work.** M5, then A1 / B2 / D2 natives in order of samples, each with a guard and an A/B. Target: `#282` at
   13 ms or less.
5. **GPU.** M6 and M7, then E1 (owner's decision on the picture), E2's keys, E3, E4, E5. Target: GPU light 15 ms or
   less, heavy 17 ms or less.
6. **Pacing.** Frame cap at the game's own (interval 1, 60), three swap images, and an A/B of `frame_cap` 60 against
   Off for even frame times.

What would change the course:

- M1 shows a per-frame simulation: lane B needs B2 in full, before the GPU work.
- M5 shows the per-draw layer spread thin, with no function above 2 %: A1 shrinks. The alternative then is a
  translator-level change in how VMX128 maps to NEON (the vector builders), which speeds every thread but costs much
  more.
- M7 shows a picture fault from the lost alpha: E1 becomes a split format, with RGB10A2 holding the exact 7e3 bits
  for targets that are not blended and RGBA16F kept for those that are.
- After E1-E5 the heavy GPU frames still sit above 17 ms: say so. Then 60 fps holds everywhere except the heaviest
  views, and the remaining choices are the owner's: a 30 fps lock for those views, or the rejected clocks and
  resolution.
