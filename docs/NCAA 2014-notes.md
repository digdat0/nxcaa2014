# NCAA Football 14 port: notes

The port of NCAA Football 14 (Xbox 360) to the PC and the Nintendo Switch with ReXGlue, from the ultimate base
(renut_nx_ultimate_base). The Switch is the goal; the PC port is the step before it. Method docs: the base's `docs/`,
and renut-nx's `docs/` (https://github.com/ChanseyIsTheBest/renut-nx, read on the web; no local copy).

## Decisions

| What | Decision | Why |
|---|---|---|
| Game files | `E:\xbox360\NCAA14\game`, a junction to `E:\xbox360\NCAA_2014_ISO_Extracted` | the input is already an extracted disc (no LIVE / PIRS / CON package, so `stfs_extract.py` has nothing to do); the junction saves 6.7 GB. The media step (8) packs a real copy, never this folder |
| `app/assets` | junction to `E:\xbox360\NCAA14\game` | the manifest reads `assets/default.xex` |
| Internal project name | `renut`, as the base | the base's CMake, post-codegen passes and renderer glue use it |
| Installer template | `E:\xbox360\renut-ultimate\installer` | the brief's `E:\renut-ultimate\installer` does not exist |
| Commits | local, as `digdat0` with the GitHub noreply address (this repo's local git config) | the user gave the address on 2026-12-03; the machine's global git email is a personal one and must not be used |
| GitHub | `origin` = https://github.com/digdat0/nxcaa2014 (private, empty on 2026-12-03) | the user gave it for "when ready"; nothing is pushed until they say. Before a push: check the files and the history for personal details (names, email addresses, user paths, home-network addresses) |

## The game

- `default.xex`: title **454109B6**, media `25ACE521`, version 0.0.0.2, original name `ncaa.exe`; entry `0x824B5F90`,
  load address `0x82000000`, image size `0x01F90000` (33.1 MB); encrypted and compressed. No title update, no DLC.
- XDK **2.0.21250** (QFE 6 on the static libraries), compiler 16.0.11886. The Direct3D library is **D3D9LTCG**
  (link-time code generation: constant arguments may be dropped from D3D functions; compare every hook's argument
  registers with `tools/arg_regs_compare.py` before the first Renut build).
- Kinect libraries linked: NUISP, NUIAUD; also XCAM, XHV2, XPARTY, XMP, XAUDIO2.
- Closest known layouts for Renut's hooks (the base's `docs/xdk-notes.md`): XDK 2.0.20871 (asura-nx, LTCG) and
  2.0.20209 (ilomilo-nx). The base's own hooks are at XDK 2.0.5632. Pac-Man Championship Edition DX's title update
  is also XDK 2.0.21250 QFE 6 (renut-nx's `xdk-versions.md`), so pacman-nx is an exact XDK match.
- Data: `data/`, `nuisp1033/`, `nxeart/`, `qkl_*.AST`, `$SystemUpdate`; 6.68 GB in all.

## Setting up the tree (2026-12-03)

Removed from the base copy (Katamari's own): `pgo/`, `pgo-inplace/`, `dist/switch/katamari-nx`,
`tools/make_katamari_tomls.py`, `app/katamari_switch*.toml`, both icons, `app/src/cpu/katamari_stage_diag.cpp`,
`app/src/cpu/katamari_wmv_ffmpeg.cpp` (its movie hook), Katamari's hand-written natives (the end of
`cpu/hot/banjo_hand_natives.h`) and the DLC pack list (`renut_engine/dlc_install.cpp`).

Emptied: `app/overrides.toml`, `app/config/renut_funcs.toml`, `app/config/renut_hooks.toml`,
`app/indirect_promotions.txt`, `cpu/hot/{hand,localized,localized_bulk}.txt`.

Changed: `app/src/katamari_keys.cpp` is now `app/src/game_keys.cpp` (keys the kept files read);
`KATAMARI_RENUT_HOOKS` OFF (Renut's hooks are still at Katamari's addresses); `KATAMARI_BUILTIN_CONFIG` OFF until this
port has its own tomls; the register-diet codegen keys and setjmp / longjmp addresses left out of
`app/renut_config.toml`.

Still carrying Katamari or Banjo addresses, to be replaced as each part is moved: Renut's D3D hooks and device
offsets (`renut_engine/gpu`), and older base sources (hot-copy and native-renderer files).

## Code generation (2026-12-03)

- Image: `.text` 0x82440000 + 0x1971BFC (25.6 MB), 87,523 `.pdata` entries; 833 generated files.
- **Generator made fast** (port's `sdk/`, not game-specific, for hand-off): the first run took 1,189 s.
  `FunctionGraph::notifyFunctionAdded` offered every new function to every function (quadratic over the `.pdata`
  registration) and `cleanupAbsorbedGapFills` compared every gap fill with every function. Now the first visits only
  functions that have had an unresolved jump, the second only functions that start close enough below to contain the
  address. After: analysis 10.7 s, a whole codegen about 60 s. Checked against the unchanged generator on one config
  snapshot (both runs from copies of the same files): the same image dump, the same warnings and all 837 output files
  identical, except the folder paths inside `codegen.d`; 1,258 s unchanged, 63 s changed.
- Functions found after codegen was first clean: `tools/pointer_fixpoint.py` accepted 1,637 from 1,646 candidates (its
  second pass accepted none), `tools/gap_sweep.py` accepted 555 from 714, a further pointer fixpoint 0, and
  `tools/built_ptr_scan.py` found 1 (the sort comparator `0x83CA81C8`, built at `0x83CC18A4` and passed in r6 with
  element size 4 to `0x82456260`); it now reports no candidates.
- `tools/post_codegen.py` in full: exit 0 after 3,919 s on this machine (473 MB of generated C++; the largest passes,
  `lr_preserve` and `r1_preserve`, hold 5-6 GB). `tools/switch_check.py` afterwards: 1,124 switches, 0 truncated,
  0 wrong targets, 0 missed (1 extra case that is never taken).
- Unresolved `b` targets (25, two runs): small complete functions with no `.pdata` entry (table lookups, atomic
  increments, pointer exchanges, one-instruction thunks); listed in `app/overrides.toml`.
- Unresolved conditional branch (1): the vtable method at `0x82C84418` was never found (it follows the previous
  function's tail with no `blr` between), and gap fill made a function of the code after its first `blr`. Declared with
  its end.
- `Function 0x83BF1F30 is 2364912 bytes, exceeds max_file_size_bytes`: a real `.pdata` function (65,908 guest bytes);
  only a warning about file splitting.
- setjmp `0x839D95C0` (hook-word check and `bnectr`, then `stfd f14,0(r3)` ... `std r13,152(r3)`; 28 callers) and
  longjmp `0x839D9190` (`mr r7,r3` ... `lfd f14,0(r7)`; 122 callers), the same shapes as Katamari's.
- lldb 23.1.5 `--batch ... detach` on Windows ended the generator it attached to: do not sample a run you need.

## PC bring-up (renderer OFF, the SDK's emulated GPU, 2026-12-03)

- `tools/build_pc.bat` builds with Renut's renderer off unless `RENUT=ON`. Renderer off did not link: `game_keys.cpp`
  and the profiler call `banjo::display_sync` and `renut::frame_stats`, which come with the renderer's file list.
  `app/src/renut_off_stubs.cpp` (added only when `BANJO_RENUT_RENDERER` is off) supplies empty ones.
- `BANJO_POST_CODEGEN=off` (new, `tools/post_codegen.py`): leaves the generator's own output, for bring-up builds
  (a codegen change then rebuilds in minutes, not an hour or more). `app/generated` holds this raw codegen now.
  **Never for a measured or shipped build: run `tools/post_codegen.py` in full first.**
- First boot stopped on "Call to invalid or unregistered function at guest address 0x83C4F538": a switch on r4 whose
  jump table at `0x83C4F55C` `built_ptr_scan.py` had reported as a function. `app/overrides.toml` now declares
  `0x83C4F538` (pointer at `0x823663D4`) and, found by the same table scan, the adjustor thunk `0x8365E550` (pointer
  at `0x82273530`); the table's address is no longer declared. (`built_ptr_scan.py` should leave jump tables out:
  for hand-off.)
- Runs: `tools/run_pc.ps1 ... -Extra "--gpu_plugin=xenos --input_script=..."`. It moved captures left by an earlier,
  interrupted run into the new run's folder (it read `$p.StartTime` after stopping the process); fixed.
- **Reached an exhibition game** (240 s run, no crash): legal screen, title, favourite team, main menu, Play Now,
  Exhibition, team select, game setup, loading, pregame, coin toss, kickoff, play calling and live plays (a sack,
  2nd & 15 at 4:44 in the 1st). Also the Nike skills trainer's 3D scene (150 s run). Audio plays (SDL frames, XMA).
  Script that reaches the game from a profile that already has a favourite team:
  `30:START,50:A,63:RIGHT,67:A,80:A,90:A,100:A,110:A,120:A,130:START,140:A,...,230:A` (every 10 s).
- Picture faults seen on the emulated GPU (not investigated; this path does not ship, compare with Renut): letters
  missing in the team names on team select (in two other runs also in menu labels), the field drawn black in play,
  and a blank white panel on the skills trainer's first screen.
- Log, not fatal: the `cache:` drive is not mounted (`cache:\`, `xml`, `tempxml`, `highlight`, `video`, `mcache`;
  the SDK leaves it so on purpose; watch it if a mode needs it); files the game probes that the disc does not have
  (`d:\data\common\debugmanager.ini`, `d:\albama_both_clusterplayer_big.ast` and similar,
  `d:\pchat\dynamicbanks_hdr.ast`); stubs `EtxProducerRegister`, `XamBackgroundDownloadGetMode`,
  `XFileFsDeviceInformation`, `IoDismountVolumeByFileHandle`.
- This PC (GTX 660 Ti) restarted without a bug check during one such run at about 95 s. Its event log shows the same
  unclean restart (event 41) every few days over the past weeks, and the repeat run completed.

## Renut's Direct3D at this game's addresses (started 2026-12-03)

- **Reference port at the same XDK:** [pacman-nx](https://github.com/ChanseyIsTheBest/pacman-nx) (GPL-3.0) on its
  Title Update 3 is XDK 2.0.21250, with Renut on deko3d. Read on the web: its device layout (`d3d.h`, `d3d_native.h`)
  and the offset zones in its `tools/renut_device_offsets_pacman.py` and `..._tu3.py`. Its hook addresses do not
  carry over, and no sibling game tree or image is on this PC to pair functions against. Its Direct3D is not known to
  be LTCG; this game's is.
- **The user's PAC-MAN CE DX package** (2026-12-03, `E:\xbox360\pacman`, read only), extracted outside the repo to
  `E:\xbox360\NCAA14\ref\pacman_dx` with `tools/stfs_extract.py`: title 58410A8C, v0.0.0.2, XDK **2.0.11164**, no
  title update (so not the 2.0.21250 build). pacman-nx's commit `2632cc76` (1.0.0) is the port of this executable,
  and its hook files also remain readable on `main` as `(base sub_X)` comments.
- **XDK signature tables** (`tools/xdk_sigmatch.py find`, the 2.0.5632 and 2.0.6534 tables): no unique place; 119 and
  131 leads, nearly all state functions the tables below place anyway.
- **State tables:** render `0x83E46C20` x101, sampler `0x83E470E0` x20, index for index as Katamari's. Checked:
  `0x8246EF78` (render 10, ZEnable), `0x8246FA70` (11, ZFunc) and `0x8246EBC0` (14, CullMode) do what Renut's native
  `RsZEnable` / `RsZFunc` / `RsCullMode` do. `tools/renut_hook_map_ncaa.py` places **222 of the 356 hook lines** from
  them; `out/renut_map/unplaced.txt` lists the other 134 (about 40 of them unhooked in Katamari too).
- **Device layout:** the offsets met so far are pacman-nx's TU3 ones: `DepthControl` 0x2934 and `ModeControl` 0x2948
  (as Katamari's), depth stencil 0x3220 (Katamari 0x30A0). The device init `0x82496098` clears 24,704 bytes (0x6080,
  128-byte aligned) and stores the creation thread id at 11016, the title-process flag at 11020 and the behaviour
  flags at 24392: all as pacman-nx's `d3d.h`. To be checked field by field before anything is moved.
- **Device init's shape** (LTCG): `0x82496098(r4 device type, r6 behaviour flags, r7 present parameters, r8 out
  device)`; it calls `0x82449E48` (stored as the thread id), `0x824A1DC8`, `0x824A2588` and `0x824A3038(device,
  parameters)`.

### Hooks placed (2026-12-03): 314, 42 unhooked

- **Pairing with Pac-Man:** pacman-nx's `2632cc76` hook files (downloaded to `E:\xbox360\NCAA14\ref\pacman-nx` with the
  user's approval) and a code generation of the user's PAC-MAN CE DX (`ref\pacman_port`). `tools/d3d_pair.py` (from
  pacman-nx's `d3d_propagate.py`, GPL-3.0) pairs 5329 functions by shape and call sites. The Pac route carried 284
  hooks; of those the state tables also place, 222 agree and none disagree.
- **Routes, in order** (`tools/renut_hook_map_ncaa.py`): hand list with its evidence (`renut_hook_map_ncaa.txt`, 30),
  state tables (222), Pac pairs (62), unhooked in Katamari (9), no place (33). `tools/renut_hook_remap_ncaa.py` wrote
  them into `d3d/hooks`; every one is at a function start (`hook_collisions.py --only-starts`).
- **LTCG argument check** (`tools/arg_regs_pac.py`, argument registers read, against Pac-Man): 305 the same, 3 differ.
  `SetPWLGamma` takes the ramp in r4 (the flagless hook form now); `UnlockResource` ignores r5; `BlockOnFence` has
  `no_kick` in r6, which the hook does not read. Six have no Pac-Man function and read the standard registers.
- **Lock forms:** `LockResource`, `LockSurface` and `Lock2DSurface` have no flags argument here (the unused-argument
  hook forms); `Lock3DSurface` keeps the base form.
- **Linked out by the game:** `Present` (a game method calls `Swap`), `AddRef`, tessellated draws, `LineTexture_LockRect`,
  `SetTexture_Inline`, `InsertCallback`, `Acquire`/`ReleaseThreadOwnership`, `BeginRingManual`.
- **Device layout:** pacman-nx's TU3 layout. `tools/renut_device_offsets_ncaa.py` composes its two zone tables from
  the base's N&B notes; every named constant of `d3d.h` / `d3d_native.h` comes out equal to pacman-nx's value (149
  lines, 0 disagreements). The offsets without a note were moved by hand from this game's code.
- **Data addresses:** render / sampler state tables `0x83E46C20` / `0x83E470E0`, format table `0x82003170`, device init
  qword `0x83E472F0`, `VdGlobalDevice` import slot `0x820008FC`, device caps `0x82003A98`, full viewport `0x820015D0`,
  no-large-pages flag `0x83EE0AB0`, Hi-Z owner `0x83F668AC`; `GetCurrentThreadId` `0x82449E48`, `XMemFree`
  `0x82493620`.

### Shaders (2026-12-03)

- The executable image holds no shader container. `tools/ncaa_shader_extract.py` finds **601** (222 vertex, 379
  pixel) in the game files: EA `BGFA1.05` archives (`qkl_*.AST`), nearly all in zlib streams, some nested
  (`qkl_boot.AST` 592, `qkl_misc.AST` 14, overlapping). The other archives showed none, which does not prove they hold
  none under another compression: Renut's `shader_capture` after play is the check.

### Another recomp of this executable

- [LegendaryDoors/NCAAFootball14Recomp](https://github.com/LegendaryDoors/NCAAFootball14Recomp) (BSD-3-Clause, PC,
  emulated GPU, its own ReXGlue fork), read on the web only, nothing taken yet. Its `default.xex` SHA-1
  (`f2d268ae652c92bb5650a7d9c2d227f325a409c7`) is ours.
- It carries a **game fix** to keep in mind: a mascot game can reach pregame before a queued in-game service request
  is drained; it defers the loading transition while draining (`0x82836FD0` start, `0x82837750` drain, `0x824F9EA8`
  transition). Also generated function lists that could be compared with ours.

## PC toolchain (this machine)

`tools/pc_env.bat` expected VS 18 Build Tools, `C:\Python314` and MSYS2 clang64. Here: VS 2026 Build Tools installed
for this port (winget), LLVM 23.1.5 (`C:\Program Files\LLVM`), Python 3.15.2 with `xxhash` 4.1.0 and `Pillow` 13.0.0
installed for it (Python 3.10, the default, cannot run the base's tools).
