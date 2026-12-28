# NCAA Football 14 port: progress log

Details and reasons are in `NCAA 2014-notes.md`.

See [performance results and next steps](NCAA-performance.md) for the Build 7 gameplay recovery and the [Build 15 results and next steps](NCAA-build15.md).

Build 15 tested December 24 at 36.92 FPS and 89.71% speed. Keep Build 14 as the baseline. Investigate simulation site 16 and render site 46 next.

| Date | Step | What | State |
|---|---|---|---|
| 2026-12-03 | 1 | Port tree made from the base, Katamari's parts removed, local git repo | done |
| 2026-12-03 | 1 | PC toolchain installed; game folder linked | done |
| 2026-12-03 | 1 | Codegen clean; generator speed fix; missing functions found; full post-codegen run; switch check clean | done |
| 2026-12-03 | 1 | PC build with the renderer off; boot fix (jump table at `0x83C4F538`) | done |
| 2026-12-03 | 1 | PC, emulated GPU: exhibition kickoff and live plays, no crash | done |
| 2026-12-03 | 1 | Renut's D3D hooks remapped for XDK 2.0.21250 LTCG (314 placed), device layout and data addresses | done |
| 2026-12-03 | 1 | Shader containers extracted from the game archives (601) | done |
| 2026-12-03 | 1 | DXC binaries fetched (approved); first PC compile with Renut stopped at one device-chunk assert, fixed | done |
| 2026-12-03 | 1 | PC build with Renut (Vulkan) to gameplay: resource memory from the game's allocator (loading crashes fixed) | done |
| 2026-12-03 | 1 | Missing 3D scene: the engine's GPU constant load hooked (camera matrices); stadium and players draw | done |
| 2026-12-03 | 1 | Black field: the CPU-read composite textures are written back to guest memory | done |
| 2026-12-03 | 1 | Washed-out crowd, dark players: the engine's ring-inline constants reach Renut's device | done |
| 2026-12-03 | 1 | Black far field and home jerseys: the composite textures' lower mip levels are written back too | done |
| 2026-12-03 | 1 | Missing field players and video screens: command-buffer replays inherit the engine's own constants | done |
| 2026-12-03 | 1 | Delta layout guard error fixed (the engine's constant marks restored before capture) | done |
| 2026-12-03 | 1 | Scorebug and menu panels: the D3D12 layer's stencil reference fixed; gameplay looks right on PC | done |
| 2026-12-03 | 1 | Built-pointer scan clean, full post-codegen run, 359 hooked addresses not bypassed | done |
| 2026-12-03 | 2 | Register entry and exit censuses: one entry exception listed, exit reads value-independent | done |
| 2026-12-03 | 3 | deko3d shader tools built; all 601 shaders compiled; first Switch NRO build | done |
| 2026-12-04 | 4 | Ryujinx: NRO boots to the main menu on deko3d after font, audio-backend and null-read fixes | in progress |
| 2026-12-04 | 4 | Crowd flicker fixed (resolves into lower mip levels), checked on PC, emulator and by the user on the console | done |
| 2026-12-04 | 6 | Console profile at stock clocks (26.8 fps mean in gameplay): the "before" measurement | done |
| 2026-12-04 | 6 | 2,483 machine copies (emulator and console samples), 48 shards; PC guard runs done, regenerated | done |
| 2026-12-04 | 6 | Switch NRO with the copies: gameplay in the emulator, staged | done |
| 2026-12-05 | 6 | Console profile with the copies: about 5 % faster (27.1 -> 28.4 fps, not a controlled A/B); renderer and hand work next | in progress |
| 2026-12-05 | 6 | Audio stutter: XAudio threads and the game's mixer raised above the game threads; emulator 43 % -> 6 % missing audio requests; staged | waiting for the console |
| 2026-12-05 | 6 | Register-diet codegen keys audited and on, 92 more copies; Switch build and switch check clean; emulator check cut short by a PC crash (NVIDIA driver error) after the team select; staged | waiting for the console |
| 2026-12-05 | 6 | Console run of the register-diet build: plays, no errors; 30.3 fps mean (28.6 before), 7-12 % higher at matching draw counts, guest CPU -11 % per frame (not a controlled A/B) | done |
| 2026-12-05 | 9 | Instrumented PGO+LTO build done (exit 0); training package staged; the user waits for the jersey fix before the training run | done |
| 2026-12-05 | 4 | Faded jersey numbers: the shader translator dropped getGradients; fixed, numbers draw complete on PC; in the new Switch build and the installer's translator | waiting for the console |
| 2026-12-05 | 6 | Grainy intro and demo videos: a wrong raw-copy rewrite in two machine copies (`sub_83231880`, `sub_8246B6C8`); tool fixed, copies patched; PC intro with every copy on: no marks; in the new Switch build | waiting for the console |
| 2026-12-05 | 9 | Instrumented PGO+LTO build with both fixes (`a1895a99`) staged for the training run; installer translator rebuilt (601 of 601 shaders) | waiting for the console |
| 2026-12-05 | 6 | Mixer (`sub_82BBCF00`, 26 % of its thread): native drafted outside the tree, not compiled; integration after the training run proposed | drafted |
| 2026-12-05 | 4 | Console: jersey numbers, helmets and intro/demo videos confirmed fixed by the user | done |
| 2026-12-05 | 9 | Training run (`a1895a99`, instrumented LTO): two identical crashes in gameplay, guest heap free (`sub_824B9228`) reads unmapped `0x79AA35C5` on worker thread `F800016C`; not out of memory (guest memory flat at 624 MB, no failed commits); no crash in the 7 earlier log sets | investigating |
| 2026-12-05 | 9 | Non-LTO, no-PGO build of the same sources (`da089364`) staged in `out/console_test_nolto` to separate LTO/instrumentation from the six restored raw stores | waiting for the console |
| 2026-12-05 | 9 | Quit-to-menu crash: all builds incl. `f9628ede` crash; bad free `0x79AA35D0` never allocated; heap-free guard hook (`nxcaa_heap_free_guard`) added, PC boot clean, not reproduced on PC; guard made reachable by `direct_calls.py --redo`; console build `d6a74961`: guard skips 79AA35D0, no crash | **confirmed fixed on console** |
| | 1 | CG-13 census and the other first censuses | not started |
| | 5-11 | | not started |

| 2026-12-06 | 9 | PGO+LTO release build: pgo-inplace merged from two training streams (--all),
enut_release_shaders.py -P fix (Python 3.10); NRO 641240cf staged in out\console_test_release | console-tested: plays, no crash, about 40 fps (GPU-bound) |
| 2026-12-06 | 9 | Release NRO has no shaders built in: `deko3d_glsl.bin` must sit beside the NRO or the screen is black/white with audio only (installer must ship it) | lesson noted |
| 2026-12-06 | 6 | Gameplay is GPU-bound (GPU 19-36 ms a frame, render thread 9-15 ms, 0 shader compiles in play); lower resolution rejected; GPU-profile build staged in out\console_test_gpuprofile | waiting for the console |
| 2026-12-06 | 5 | Shader predictor brought in (tools from the base; cache tag kept at bnx4 for our NRO). Sample 598 records -> 9,232 predicted pipelines; 7,015 variants (883 recorded + predicted), 6.1 MB, version 2, 0 failed. Staged with the GPU-profile settings in out\console_test_predicted | waiting for the console |
| 2026-12-06 | 5 | Predicted cache first run (1518) did not load: version 2 (zstd) is not read by this NRO; converted to version 1 (7,015 variants, 27 MB). Rerun (1528): 7,019 variants read in 438 ms, 4 compiles at boot (same as before), none in play; gameplay still GPU-bound, about 33-40 fps, GPU 19-36 ms a frame, same as 1504 | done: prediction gives no gameplay gain; GPU work next |
| 2026-12-06 | 6 | RenderDoc (existing PC gameplay capture, Dec 4 build): 5 full-frame resolves all read later, none skippable; draw 8899 is a real filter, not a no-op; ping-pong targets would remove copies (not tried). Fresh capture with the current build needed to find 861FBA37 | analysis |
| 2026-12-06 | 6 | GPU static analysis (cost per shaded pixel): resolves at the copy floor, 861FBA37 about 4x a plain draw, about 4.2 ms in near-zero-pixel draws; ceiling diagnostics (A/B 400-415) drafted, not built | drafted |
| 2026-12-06 | 6 | GPU test menu row (L+R+- opens the game menu; first row holds one diagnostic off live, no config edit); built, console run 1928: all 17 holds logged | done |
| 2026-12-06 | 6 | Console diag run (1928): per-shader GPU table of live play (about 24-28 ms a frame in the timing mode): colour+depth resolves about 4.3, 861FBA37 about 3.0-3.2 (one 1280x720 draw), C4DF27BD 1.6, D010BFD1 1.3-2.4, 4C021E9D 0.9-1.2; skip-toggle totals too noisy (scene swings 17-37 ms) | analysis |
| 2026-12-06 | 6 | 861FBA37 is already specialised by the base (plain-fetch spec, 396 pipelines in 10 s), so no dead conversion code to bake; 9 bilinear fetches at about 3.2 ns/px look texture-rate bound. Pixel-identical shader cuts are small; the big item is the resolve copies (ping-pong), a risky renderer change | decision pending |
| 2026-12-06 | 6 | Found the base's dmc_renut_handover_fullscreen_take (off): our post chain's draws over resolved targets force 2,600-3,600 copies drawn after all per 10 s; staged out/console_test_take (toml only, same release NRO); not exact (corners unchecked), the user's decision | waiting for the console |
| 2026-12-09 | 6 | Full-screen take made checkable (shader list plus corner check, live menu row "Skip full-screen copies", [take] counters), GPU profile list longer with a total of the rest, exponent-adjust warning reworded (it is applied); depth resolve skip dropped (the forcing draws write depth only in part) | built, console run pending |
| 2026-12-09 | 6 | Shader caches merged (7,056 entries); bundled test package staged in out/console_test_bundle (NRO 92451038), ELF kept | waiting for the user's test |
| 2026-12-09 | 6 | Console run 2109 (bundle): Checked took 0 draws, all kept for shape or tests (the rule takes only rect or quad lists; the PC capture's post draws are 3-vertex triangles, not yet confirmed on console); gameplay GPU about 19-31 ms, 3D scene 12-14 ms, resolves about 2.3 plus 0.5 depth; render thread 9-20 ms; shader cache: 0 compiles | analysed, fix not made |
| 2026-12-09 | 6 | Handoff for a review toward 60 fps (HANDOFF-60FPS.md and its prompt). New from the logs: in many gameplay windows the game thread hardly waits for the renderer, so "GPU-bound" is only partly true; process CPU about 85 ms of core time a frame | written |
| 2026-12-10 | 6 | Audio fix: XMA kicker on the system core at priority 45 (core move alone chopped the audio) | done, console-tested |
| 2026-12-12 | 6 | PGO: training build, streams merged, PGO-use build (LTO); shader files `deko3d_glsl.bin` and `deko3d_shaders.bin` stay beside the NRO | done |
| 2026-12-16 | 6 | Review and merge of the upstream dev's ports (renut_nx_ultimate_base) onto branch `ultimate`; GPU round ports 794-795 (commit 3fdac750) | done |
| 2026-12-17 | 6 | PGO-use build of the merged tree on the console: plays, about 40 fps; code and a prerelease pushed to digdat0/nxcaa2014 (private), README rewritten, installer linked | done |
| 2026-12-18 | 6 | In-run A/B sweep of 11 switches (5-s halves, 5-8 pairs each): weak, and a second sweep (10-s halves, 4 switches) did not repeat it, so no default is proven; 95 and 530 are back ON through the toml | measured |
| 2026-12-18 | 6 | Two console crashes during sweep runs, both a game worker thread: a call through a null function pointer (06:29) and a read of guest 0x09000004 (09:05, a table entry used as a pointer; looks like a race in the game's own threads). Neither tied to a switch flip | open |
| 2026-12-18 | 6 | Commit 230cc959: a null guest call is logged (`[null call #n]`) and returns 0 instead of aborting (`ncaa_null_call_guard`, default on). It does not cover the bad-pointer read. That commit also set A/B 95 and 530 off in code; commit 8a141343 sets them back on (the card's toml already had them on) | built, console-tested: 27 min, no crash |
| 2026-12-18 | 6 | Clean run (new NRO, sha256 60d6b68a..., no sweep): mean 41.4 fps, median 40.5, 10th percentile 34.6, 9 of 165 ten-second windows at 55 or more; GPU about 20.5 ms a frame; 1 % lows 15-18 fps | measured |
| 2026-12-18 | 6 | CPU profile (stack samples resolved with the unstripped ELF `app/out/switch-pgo-use/renut`): CPU 280-380 % of 400; guest game code 76 % of samples, flat (top function 4 %); the critical guest thread is about 79 % CPU (about 20 % in code at 0x8246xxxx, about 8 % our draw capture); render thread flat, FastDrawLocked about 26 % of it; core 3 idle about 24 % while game threads sit on cores 0-2 (`banjo_system_core = 2` would allow core 3; untested) | measured, no code change worth a build |
| 2026-12-18 | 6 | GPU: the 1280x720 colour+depth pass is 13 ms of 19 ms (1,300 draws, about 5.8M pixels shaded, about 6 times the screen); resolves 2.3 ms. A toml with the per-shader GPU profile is on the card (`renut.toml`; the clean one is `renut.toml.clean`) | waiting for the user's run; the shaders it ranks decide the next code change |
| 2026-12-18 | 6 | `banjo_system_core = 2` on the console (toml): game threads on all four cores, core 3 idle 17 % (was 24), mean 42.4 fps (was 41.4), median 41.7, 1 % tail unchanged, no crash, audio fine; now the code default (not built yet) | console-tested |
| 2026-12-18 | 6 | Per-shader GPU profile on the console (4,402 frames, 81 blocks, `renut.toml.shaders`): GPU 18.8 ms a frame. Resolves 2.74 ms (14.6 %), full-screen post shaders `C4DF27BD` 1.34, `861FBA37` 1.16, `4C021E9D` 0.80, `EF462022` 0.71 (about 4 ms together), `D010BFD1` 0.91 (20 draws), `2011AB2B` blended 0.70 (105 draws), `573DB6DC` 0.66 (85 draws, 0.17 M pixels, about 4 ns a pixel: per-draw or vertex bound), depth resolves 0.43, present 0.46. No crash | measured |
| 2026-12-18 | 6 | `861FBA37` read: the console FXAA filter (five bilinear reads a pixel from an FP16 source, half rate on Maxwell; flat areas already skip the extra reads). No pixel-identical speed-up found. Switching it off is a picture change and needs a code change and a build: the only skip switch (`banjo_renut_diag_skip_shaders`) leaves the target without its output | analysed, not changed |
| 2026-12-18 | 6 | Honest ceiling: the 2026-12-09 review (REVIEW-60FPS.md section 5) said 60 fps through real plays does not add up with the pixels held identical (light play 45-55, heavy 35-45). Today: mean 42. The CPU is flat (critical guest thread about 79 % CPU, no function over 4 %; render thread flat, already tuned by earlier ports), so what is left is small pixel-identical items (about 1 ms each) or picture settings | conclusion |
| 2026-12-18 | 6 | Not tested yet: `renut_format_7e3_rg11b10 = true` (toml, no build): the scene's float buffer as 11:11:10 instead of FP16, half the bytes of the scene target and its resolves; review estimate 2-5 ms of GPU; a small picture change (no alpha in that buffer, less colour precision in bright areas). Needs the user's yes | proposed |
| 2026-12-18 | 6 | Next build (not started) carries: A/B 95 and 530 defaults back on, `banjo_system_core` default 2 (both committed), plus whatever shader or format change the user accepts | planned |
| 2026-12-18 | 6 | 7_overlap toml (`rr6_frames_ahead = 2`, `ssasr_handover_pingpong`): 43.0 fps (baselines 40.3-42.1) but a null-call freeze; frames-ahead 2 dropped | measured, dropped |
| 2026-12-18 | 6 | 8_census build: only 8246B6C8 repeats its inputs (71 %), so memoising saves at most about 0.5 ms; white 3D scene from a probe on Renut-hooked 82468FA0 (fixed, rule noted) | measured, dropped |
| 2026-12-18 | 6 | "Skip D3D packet writes" withdrawn: 0x8244-0x8248 is mostly the game's own render code; `ssasr_submit_worker` on core 3: exact, no gain (42.1 fps) | measured, not kept |
| 2026-12-18 | 6 | Resolve census and split: resolves 3.05 ms a frame; `nxcaa_fused_fp10_exact` written (scene's 10-bit resolve in one pass, bit-exact cases only) | built |
| 2026-12-19 | 6 | 14_crowd_ab (crowd switch hooked at Swap): crowd + seats cost 3.1 fps, GPU 2.4 ms, render thread 1.3 ms; 15_menu_settings: port SMAA never runs in NCAA, upscaling/dynamic resolution no gain | measured |
| 2026-12-19 | 6 | 16_stack_ab (matched draw counts): C4DF27BD 2.7 ms, D010BFD1 about 1.5, 861FBA37 0.8, EF462022 and all colour resolves about 0; fused fp10 saves about 2.9 ms (kept on) | measured |
| 2026-12-19 | 6 | 17_midkick (run 026): extra kicks split 0 lists (`banjo_deko3d_kick_submit` off by default on Switch); toml fixed. Run 026 froze with the stack sampler off, so the sampler is not the cause | no result; freeze open |
| 2026-12-19 | 6 | Audit of base features never set up for NCAA: memory predictor, library natives, threading keys, log-decided keys (memory note ncaa14-base-features-unused) | written |
| 2026-12-19 | 6 | Base sync: ports 791-987 (4618885d) merged in worktree ncaa-base987, branch base-sync-987 (cb9b00cb, 0b88cf35), never pushed | done |
| 2026-12-20 | 6 | PC recorder for the predictor: built (exe size and audio fixes, c96a20e1) but three runs never reached gameplay; paused. Threading census from it: striped handle lookup and direct-futex critsec staged in 18_base987; PulseEvent unused | paused |
| 2026-12-20 | 6 | Merge leftovers fixed: white PC picture (shader helper twice), base gradient form off by default, NCAA A/B 731-733 moved to 901-903 | done |
| 2026-12-20 | 6 | Hand natives: 7 animation/draw-record natives (`ncaa_hand_anim.h`), memcpy 82FF6A00, state flush 8246AC80, copy lines back for 82467FD8/82469110; PC guard 0 differences, 57,500 side-by-side cases 0 differences | done, uncommitted |
| 2026-12-20 | 9 | PGO retrained on the worktree; release NRO 137,913,696 bytes on the card | done |
| 2026-12-20 | 6 | Console run renut_028: 44.1 fps mean, median 44.2, worst 30.8, GPU 17.5 ms (12-19: 41-47); ran the 17_midkick toml by mistake (kicks + splitting on, base A/B 733 flipping); null-call freeze at 22:18, same as 12-18 | measured, within noise |
| 2026-12-20 | 6 | Freeze analysis: main thread waits forever in job wait sub_82488530 after workers skip null job callbacks; diagnostic build logs the caller and dumps all guest chains on the first null call (NRO built 23:09) | waiting for the console |
| 2026-12-23 | Performance 6–7 | Higher FPS still felt slow in Build 6. Build 7 prioritized in-game simulation and measured clock advances separately from swaps. Tester reported near-normal play at 38.52 FPS and 90.96% speed. | measured |
| 2026-12-23 | Performance 8–10 | Build 8 preserved the improved feel. Build 10 set the best measured average of this series at 39.22 FPS and 91.70% speed. | measured |
| 2026-12-23 | Performance 11 | 37.28 FPS and 89.94% speed. Source and NRO checkpoint published under `build-2026-12-23-perf11`. | measured |
| 2026-12-23 | Performance 12 | Restored simulation priority throughout waits, revised command capture and GPU submission, enabled timing in hot paths. NRO and unchanged Test C verified on Switch. | 37.82 FPS at 92.85% speed before the menu change, 29.73 FPS at 96.42% with the limiter |
| 2026-12-23 | Performance 13 | Command worker filters uniforms, reuses layouts and trims uploads. | 37.91 FPS, 91.60% speed |
| 2026-12-24 | Performance 14 | Fused conversion, parent matrix reuse, queue scan and dispatcher timing. Replay trigger never fired. | 38.56 FPS, 93.02% speed |
| 2026-12-24 | Performance 15 | Sparse simulation scans, bounded job polling, indexed replay lookup, weighted kicks and nested timing. NRO and Test C verified locally. | Awaiting hardware |
