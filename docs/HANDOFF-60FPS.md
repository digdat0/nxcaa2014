**Start with the [independent review handoff after Build 15](HANDOFF-BUILD14-REVIEW.md).** The material below is historical.

# NCAA Football 14 on Switch: technical handoff (2026-12-09)

This handoff is historical. [Build 15](NCAA-build15.md) was tested on Switch at 36.92 FPS and 89.71% speed. Use Build 14 as the baseline for [next steps](NCAA-build15.md#recommended-build-16-work).

State of the port, how it is built, what has been measured and what has been done about speed. Longer history:
`NCAA 2014-notes.md` (reasons and evidence) and `NCAA 2014-progress.md` (one line a step).

## 1. State

- Xbox 360 NCAA Football 14 (title 454109B6, XDK 2.0.21250, LTCG Direct3D) statically recompiled with ReXGlue, from
  `renut_nx_ultimate_base`. Project output name: `nxcaa2014`. The Switch is the goal; the PC build is a tool.
- **Plays on the console**: boot, menus, exhibition games, drills, audio. Fixed on console: black field, missing
  facemasks, crowd strobing, jersey numbers, helmets, grainy videos, audio stutter, quit-to-menu crash.
- **Speed**: gameplay about 30-42 fps (mean about 36-39) at CPU 1020 MHz, GPU 460.8 MHz, memory 1331.2 MHz. Menus 60.
- Not done: web installer finished and tested (`E:\xbox360\NCAA14\installer`), media compression, final package,
  upstream fix patches, the CG-13 census.

## 2. Performance: the measurements

All from the user's hand-played console sessions. Two sessions are never a controlled comparison: the scene alone moves
a 10 s window by +-5 ms or more.

### 2.1 Frame level

| Log (E:\NXCAA2014LOGS) | Build | fps | render thread ms | GPU ms |
|---|---|---|---|---|
| LOGS 12062026-1856 (256 windows, sampling on) | PGO+LTO release 641240cf | 38.9 | 11.5 | 22.6 |
| LOGS 12092026-2109 (50 windows, newest) | 92451038 | 35.8 | 14.9 | 23.8 |

(Windows with more than 150,000 draws per 10 s; GPU profiling was on in both.) Why the render thread is higher in the
newer run is not known. One thing not checked: `draw.cpp` changed after the PGO training, and a changed function gets no
profile (`building.md` section 4).

### 2.2 What limits the frame: not one thing

**The notes and progress log say "gameplay is GPU-bound". A check made for this handoff shows that is only partly
true.** The renderer logs how long the game thread waits for it (Swap's frames-ahead limit, fences, display):

| Log, gameplay windows | n | frame ms | GPU ms | render ms | game thread waits, ms per second |
|---|---|---|---|---|---|
| 2109, waits under 20 ms/s | 25 of 50 | 26.6 | 20.6 | 16.2 | 3 |
| 2109, waits over 100 ms/s | 12 | 30.1 | 28.7 | 11.7 | 266 |
| 1856, waits under 20 ms/s | 82 of 256 | 27.1 | 20.7 | 13.4 | 3 |
| 1856, waits over 100 ms/s | 121 | 26.5 | 22.3 | 9.4 | 287 |

In many windows the game thread almost never waits for the renderer, yet frames take 26-27 ms. If these counters cover
every way the game waits on the renderer (not verified), the game's own side sets the frame there.

Supporting figures:

- Process CPU 309 % of 400 % at 36.5 fps (2109): about **85 ms of core time per frame**. 60 fps has 66.7 ms of core
  time per frame on four cores, and game threads are confined to cores 0-2 (mask 0x7). Part of the total is real-time
  work (audio) that does not grow with fps, and part may be spin or short-sleep polling; neither is separated.
- Older build (d8e769de, before most CPU work) at CPU 1785 / GPU 921.6 / memory 1600 MHz (LOGS 12042026-1516): GPU
  mostly 12-20 ms, yet about 35-40 fps. No current build has been measured with raised clocks.

So 60 fps (16.7 ms) needs progress on **GPU time, the heaviest game threads, the render thread and total CPU**.

### 2.3 Threads (LOGS 1856, per frame at 38.9 fps; names are the guest start address plus a handle)

| Thread (role is inferred from its hot functions) | CPU % of a core | about ms per frame |
|---|---|---|
| `XT@82FFA450` #1: draws / D3D submission side (hot in `sub_8246xxxx`) | 70 | 17.9 |
| `XT@82FFA450` #2: unknown game work, flat profile (top function 3.4 %) | 60 | 15.3 |
| Render thread (priority 0x2C, core 1) | 49 | 12.6 |
| Audio mixer (`sub_82BDD508` is 32 % of it) | 38 | real time |
| Three identical workers (`sub_83176AE8`, `sub_83166148`, `sub_83654158`) | 19 each | 4.9 each |
| XMA decoder (`_malloc_r` 30 % and `_free_r` 6 % of its samples) | 13 | real time |

Core 3 (system core) is about 40 % idle.

Top functions over all threads (share of 110,248 pc samples): `sub_82BDD508` 3.5, `FastDrawLocked` 2.2 (+0.5),
`record::Worker` 1.9, `PushFloatConstants` 1.8, `sub_83176AE8` 1.8, `sub_82AC2F90` 1.5, `memcpy` 1.5, `sub_83166148`
1.5, `sub_83654158` 1.4, `_malloc_r` 1.2, `sub_82469110` 1.1. Guest functions are 72 % of samples. The guest profile is
very flat.

Render thread: `FastDrawLocked` 17 + 4 %, `PushFloatConstants` 14 %, `Replay` 7 %, `FillTextures` 7 %,
`WholeGeometryTry` 6 %, `PagesClean` 5 %, `ConvertVertices` 4 %. About 1,000-1,500 draws a frame, over 97 % on the fast
path, about 40-55 % replayed from guest command buffers.

To symbolise samples: the sampled NRO's ELF (`out\console_symbols\<hash>\renut.elf`) with `aarch64-none-elf-nm`, or
`tools/switch_hot_*.py` with that build's `renut.map`.

### 2.4 GPU time by kind of work (LOGS 2109, blocks over 15 ms, mean 23.8 ms)

| Work | ms | M pixels shaded |
|---|---|---|
| Draws into 1280x720 colour+depth (about 970 draws) | 16.05 | 7.70 |
| Colour resolves (copies) | 2.88 | 4.59 |
| 640x360 colour draws | 1.14 | 0.73 |
| 320x180 colour | 0.78 | 0.14 |
| 1280x720 colour only | 0.65 | 0.92 |
| Present and overlays | 0.48 | 0.93 |
| Depth resolves | 0.45 | 0.92 |
| Shadow and other targets | about 1.4 | |

The first row is **not just the 3D scene**: it includes full-screen post passes that have depth bound (next table).

### 2.5 GPU time by pixel shader (LOGS 12062026-1928, per-shader timing mode, mean 25.6 ms)

The mode runs at about 4 fps, so use shares, not fps. `px` is millions of pixels shaded a frame.

| ms | px | draws | pass |
|---|---|---|---|
| 4.12 | 5.69 | | colour resolves |
| 2.63 | 0.85 | 1 | PS 861FBA37CA9C1A4D (FXAA-like edge pass, 9 bilinear fetches) |
| 1.55 | 0.87 | 1 | PS C4DF27BD64DA14A4 |
| 1.06 | 0.34 | | PS EF462022CBC45650 |
| 1.04 | 0.87 | 30 | PS D010BFD16EDAF045 |
| 0.90 | 0.52 | 2 | PS 4C021E9D96E41188 |
| 0.80 | 0.18 | 96 | PS 573DB6DCF09FF392 |
| 0.64 | 0.46 | 22 | PS 7DB48CE9335E2B9F (blended) |
| 0.60 | 0.37 | 5 | PS A0657456C0B73ABB |
| 0.54 | 0.76 | 103 | PS 2011AB2B2C1445E5 (blended) |
| 0.53 | 0.09 | 108 | PS 636909666BC35507 (1024x1024) |

Below these is a long tail of shaders at 0.5 ms or less, many with hundreds of draws that shade almost no pixels.

## 3. What has been done for speed

| Work | Result |
|---|---|
| Machine copies ("localized" native copies) of 2,575 sampled guest functions, in place | about +5 % (27.1 to 28.4 fps, not controlled). The two heaviest guest threads did not gain |
| Register codegen keys (`non_volatile_as_local`, `elide_lr_stores`, `non_argument_as_local`), after audits | 7-12 % more fps at matched draw counts, guest CPU per frame -11 % |
| The base's post-codegen passes and `BANJO_GEN_*` options | on (see the list in `tools/post_codegen.py`) |
| PGO + LTO (`pgo-inplace/`, trained on the console) | release plays at about 40 fps; its own share was not isolated |
| CG-13 one flush mode (`BLUR_FPCR_ONE_MODE`) | on in the Switch build; its census for this game is **not done** |
| Audio thread priorities | fixed the stutter |
| Shader variant predictor, 7,056-variant DKSH cache | no compiles in play; no fps change |
| Resolve hand-over (base, on) | per 10 s about 5,000-7,500 copies avoided, 3,000-5,600 still made when a later draw writes the target |
| Full-screen "take" of a handed-over target (`nxcaa_fullscreen_take`) | **took 0 draws on the console**: the rule accepts rectangle and quad lists only. A PC capture suggests the post draws are 3-vertex triangle lists (not confirmed on console) |
| Pixel shader 861FBA37 | already specialised by the base (plain fetches); looks texture-rate bound (not confirmed) |
| RenderDoc on a PC gameplay frame | every full-frame copy is read by a later draw that writes the same target; one suspected no-op pass is a real filter |

Rejected by the user: lowering the resolution.

Not yet done or measured: a GPU / CPU / memory clock sweep on a current build (the A/B diagnostics for per-pass ceilings
exist, targets 400-415, but scene noise made the manual holds unreadable); an in-run A/B of the CPU keys; analysis of
what the two heaviest game threads wait for; a census of spin and sleep time.

## 4. Architecture

- **Recompiled guest code**: `app/generated` (about 626 MB of C++, not committed), one C++ function per PowerPC
  function, a `PPCContext` for registers, guest memory in a host window. Hooks replace chosen guest functions.
- **SDK**: `sdk/` (ReXGlue runtime: kernel, threads, filesystem, XMA / XAudio, input, Switch platform layer). Guest
  threads are real host threads. `ctx` / memory ordering and the Switch form of addresses are in `sdk/include/rex/ppc`.
- **Renderer (Renut)**: `app/src/renut_engine/gpu`. The game's static D3D9 library is hooked at the API level (314
  hooks in `d3d/hooks`; no GPU emulation). Game threads record device snapshots / deltas into a queue; one render
  thread (`backend/queued.cpp`, `render_thread.cpp`) turns them into plume calls; plume drives deko3d on Switch (D3D12 /
  Vulkan on PC). A record worker plays the command stream (`banjo_renut_record.cpp`). `render/draw.cpp` (21,000 lines)
  holds draw, resolve, hand-over and constant paths. EDRAM is not emulated: each guest surface is a host image and
  resolves are copies or hand-overs.
- **Shaders**: 601 Xenos containers (222 vertex, 379 pixel) from the game's `qkl_*.AST` archives, translated by
  XenosRecomp (`app/thirdparty/reblue-XenosRecomp`) to HLSL, SPIR-V and GLSL (`tools/deko3d_glsl*.py` optimisation
  passes), compiled on the device by uam with a DKSH cache (`banjo_renut_deko3d.cpp`; cache **version 1** only, tag
  `uam110-sw8-bnx4`). Specialisation constants fold fetch conversions per pipeline.
- **Machine copies**: `app/src/cpu/hot/localized_bulk.txt` lists the functions; `tools/localize_native.py` writes the
  copies into `app/generated/hot`; 48 shard files compile them. On Switch they replace the generated function in place.
  Hand-written natives: `hot/hand.txt` (empty for this game).
- **App**: `app/src/renut_app.h` (paths, cache drive, menu rows), `game_menu.cpp`, `ncaa_audio.cpp`,
  `cpu/nxcaa_heap_free_guard.cpp`.

### Game-specific fixes that optimisations must not break

Details in the notes.

- Resource memory comes from the game's own `XMemAlloc` (it owns about 396 MB of the 512 MB).
- Camera and other constants arrive through GPU packets (`0x82468FA0`, `0x82468ED8`); hooked in `d3d/hooks/state.cpp`,
  and command-buffer replays inherit them. These functions are also on the hottest game thread's side.
- Composite textures (field, uniforms, crowd) are resolved and read back to guest memory, all mip levels.
- Resolves into lower mip levels need real mip chains (`ncaa_renut_resolve_mips`).
- deko3d has 16 vertex buffers: the zero stream is aliased to a free slot (facemasks).
- The translator now emits `getGradients` (jersey numbers).
- A bad guest heap free is skipped (`nxcaa_heap_free_guard`).
- A wrong "raw store" rewrite in two machine copies broke video; `tools/ssasr_native_gen.py` fixed.
- After adding a hook run `tools/hook_bypass_check.py`: direct calls can skip it.

## 5. Build

Windows 10, devkitPro (devkitA64 GCC 16.1, libnx, deko3d), VS 18 Build Tools (CMake, Ninja), LLVM 23, Python 3.15 for
the base's tools. `building.md` is the base's full guide (its file names are Katamari's in places).

| Step | Command | Time on this PC |
|---|---|---|
| Host SDK and generator | `tools\build_host.bat` | |
| Code generation | `powershell -File tools\codegen.ps1` | about 1 min |
| Post-codegen passes (always the whole script) | `python tools\post_codegen.py` | 65-75 min, 5-6 GB of RAM |
| PC build / run | `tools\build_pc.bat`, `tools\run_pc.ps1` | full about 28 min at 6 jobs |
| Shaders | `tools\ncaa_shader_extract.py`, `tools\switch_shaders.ps1`, `tools\renut_release_shaders.py` | |
| Switch everyday build (`app\out\switch`) | `tools\build_switch.bat` | |
| Switch release (PGO use + LTO, `app\out\switch-pgo-use`) | `tools\build_switch_release.bat` | the LTO link alone 40-70 min |

- Batch files must be run with `& $env:ComSpec /c` from PowerShell on this PC (`cmd` is shadowed). `JOBS` limits
  parallel compiles; the machine has crashed under load, so builds, emulator runs and heavy tools run one at a time.
- A build task's exit code can mislead; check the log's end. The output is `renut.nro`, copied to `nxcaa2014.nro`.
- A change to the generated PCH recompiles all game code.
- **PGO**: build with `-DBANJO_PGO=generate -DBANJO_SWITCH_LTO=ON`, play on the console (it writes
  `banjo_pgo_<N>.stream`), `python tools\pgo_merge.py <folder> pgo-inplace`, then the release build. `pgo-inplace/` is
  not committed. Train again after changing hot functions.
- The release NRO has **no shaders inside**: `deko3d_glsl.bin` must sit beside it (else a blank screen with audio).
- Test package: `E:\xbox360\NCAA14\out\console_test_bundle\switch\nxcaa2014\` (NRO, `deko3d_glsl.bin`,
  `deko3d_shaders.bin`, `renut.toml`); ELF in `out\console_test_bundle\symbols`.

## 6. Measuring

- `renut.toml` beside the NRO: `log_level="info"`, `log_file_writer=true`; `renut_gpu_profile=10.0` with
  `renut_gpu_profile_counters=true` (GPU by kind); `banjo_renut_diag_gpu_shaders=true` (per shader, about 4 fps);
  `switch_profile_stacks=true` (CPU sampling, costs speed).
- `renut_001.log`: the `[renut] 10.0 s:` lines (fps, render, GPU, draws), frame pacing, waits, hand-over counters.
  `rex\rex_profile.log`: clocks, per-thread CPU, audio, samples.
- In-run A/B: `banjo_renut_ab_target(s)`, `banjo_renut_ab_s`; summed by `tools/ab_halves.py`. The in-game menu opens
  with L+R+- (`input_menu_combo`) and can hold or switch settings live.
- CPU copy checks: `tools/run_pc_verify.ps1`, the guard build (`tools/build_switch_guard.bat`).
- Pictures: RenderDoc 1.46 on PC D3D12 (`tools/run_pc_rdc.ps1`, `tools/rdc_*.py`). Under Ryujinx it sees only
  presentation. This PC's replay returns no GPU timer results.
- The emulator (Ryujinx) has crashed this PC with an NVIDIA driver error: ask the user before running it.

## 7. The user's rules

- Pixel-identical by default. Anything that changes the picture is a separate setting and the user's decision.
- The console decides performance; PC and emulator are proxies. Judge at CPU 1020 MHz. A PC "less work" result is only a
  candidate. A console A/B is the same NRO both ways (in-run A/B or ABBA) with a control from the same session.
- Remove work; do not just move it to another thread or core.
- Every console run needs the user's word; the user runs the tests by hand. The console is shared with other port
  sessions; on its SD card only this port's folder is touched and nothing is deleted.
- Never two builds at once, never a build during an emulator run, never edit sources while a build compiles. Check disk
  space first (45 GB free on E: today). Stop only programs you started.
- Commit locally with the identity of the existing commits (a GitHub noreply address), never push unless asked. No game
  data in git or uploads. Check for personal details before anything is published.
- No downloads or system setting changes without the user's approval. `E:\xbox360\renut-ultimate\base` is read-only.
- Keep the notes and progress log current. Credit Renut's renderer, the ultimate base and the ports whose fixes it
  carries; GPL-3.0 where the sources are.
