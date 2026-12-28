# NCAA Football 14 port: notes

**December 24, 2026.** Build 15 confirmed the render target at site 31. Its child 82449228 took 25.44 ms/swap. Simulation child 8352BC88 took 19.94 ms/process including 7.34 ms in guest waits. See [results and next steps](NCAA-build15.md).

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
  the SDK leaves it so on purpose; mounted by the app since, see "The `cache:` drive"); files the game probes that
  the disc does not have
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

### First build with Renut (2026-12-03)

- **DXC:** Microsoft's release zip `dxc_2026_11_26.zip` (v1.10.2611, sha256
  `c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113`, downloaded with the user's approval), its x64
  `bin` and `lib` files in `app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin` (git-ignored; docs/building.md
  section 2).
- **Delta chain:** with the private unread range at 11008-12224 the render thread compares **40** device chunks (N&B
  39). `backend/queued.cpp`'s `static_assert` says so. The runtime layout guard and the snapshot-delta verify (first
  census) still have to confirm the range.

### First Renut runs (2026-12-03)

- The build links (one job beside another session's emulator run, once, on the user's word).
- PC default backend is `renut_gpu_backend = "d3d12"`; the Vulkan runs pass `--renut_gpu_backend=vulkan`.
- **Command buffers: this game uses them.** The first run (D3D12) faulted 15 s in: Katamari leaves the three command
  buffer functions unhooked, so the game recorded natively over Renut's ring and `0x82471718` read a bad segment list.
  Now hooked (`d3d/hooks/device.cpp`; evidence in `tools/renut_hook_map_ncaa.txt`):

  | Function | Address | Note |
  |---|---|---|
  | `D3DDevice_BeginCommandBuffer` | `0x824A5B98` | keeps `pPersistTags` (r7); rects r8, TileCount r9 (new `_persist_hook` form). One caller, `0x836BC1C8`, passes no persist tags |
  | `D3DDevice_EndCommandBuffer` | `0x824A6108` | caller `0x836B3220` |
  | `D3DDevice_RunCommandBuffer` | `0x82471718` | caller `0x824679E8`. A `Common` type of 10 takes another path in the original (`0x824A6CF8`); not seen yet |

  `0x824A6540` (called before End, returns sizes) and `0x824A6698` (writes token 1407 into the ring) are left native.
  The game records on a second device (type 2).
- The next runs showed legal screen, title, menus, team select, game setup and loading, then faulted while loading
  into the game at changing addresses (`0x8247F690`, a vector store to a bad destination; `serializeIndStream failed
  with error: 8007000e`). Behind both: **guest physical memory ran out** (`D3D: ... bytes of physical memory not
  available`, thousands of lines).
- **Cause (game-specific):** this game replaces `XMemAlloc` / `XMemFree` (`0x82441AA0` / `0x82493620`) with its own
  memory manager, which takes about 396 MB of the 512 MB from the kernel at boot and serves D3D's resource data out of
  those pools. Renut's resource hooks asked the kernel instead (N&B's and Katamari's `XMemAlloc` do), so every
  texture and buffer came on top of the pools. A temporary SDK diagnostic (live physical allocations by guest call
  chain; the same boot on Renut and on the emulated GPU) showed it: at the first failure 429.6 MB live, 396 MB of it
  the manager's, the growth after boot 2,200 allocations from `CreateVertexBuffer` / `CreateIndexBuffer` /
  `CreateTexture`.
- **Fix:** `d3d/hooks/resource.cpp` allocates resource data with the game's `XMemAlloc` and D3D's own attributes
  (read from `0x82498140` and `0x824A0C90`: vertex buffers `0xA2800000`-based, textures `0x8C800000`-based) and frees
  it with its `XMemFree`. Headers stay in the renderer's record blocks. With it a 240 s run loads the exhibition game
  and plays downs with no fault and no allocation failure.

### The missing 3D scene (2026-12-03)

With the memory fix, menus and overlays drew, but stadium, field and players did not (D3D12 and Vulkan alike).

- **Found in a RenderDoc capture** (D3D12, in a play): the scene pass's 893 draws wrote neither colour nor depth.
  Their vertex shader output was `(0,0,0,0)` for every vertex: the matrix it multiplies by, vertex `c156`-`c159`,
  was zero in the bound constants, with the registers around it filled.
- **Ruled out by runs:** delta snapshots (`banjo_renut_snapshot_deltas=false`: the same picture) and replay
  inheritance (`banjo_renut_replay_inherits=true`: the same). The delta layout guard passes. The scene draws are
  recorded on a second device (`A34C0000`; the title device is `A39D0000`) with no inherit tags and replayed.
- **Cause (game-specific):** the engine loads some float constants, its camera matrices among them, with a GPU
  `LOAD_ALU_CONSTANT` packet that reads them from memory (`0x82468FA0`: device, stage, start register, data, register
  count; called through `0x82469020`, from the engine's setter `0x82466230` when its flag asks for it). They never
  reach the device's constant shadow, which is what Renut reads.
- **Fix:** `d3d/hooks/state.cpp`, `GpuLoadShaderConstants_hook`: copies the registers into the device at the call and
  marks them pending, then runs the original. Assumption to revisit if a draw ever shows stale values: the data is
  read at the call, while the console reads it when the GPU runs the packet.
- **After it:** stadium, stands, lights and players draw in gameplay and the pregame show; steady 65 fps on this PC.
- **Still wrong** at that point: the crowd and stands washed out (white and pink), players dark and the field black.
  The two faults below explain it.

### Black field: composite textures the CPU reads (2026-12-03)

- **Seen:** in the capture the field draw sampled a 256x512 BC3 and a 1024x2048 BC1 texture that were all zero. The
  emulated GPU had the same black field with its default `readback_resolve=none`, and drew it correctly with
  `--readback_resolve=full`.
- **Cause (game-specific):** while loading, the game draws composite art (field, uniforms, crowd) on the GPU, resolves
  it and compresses it on the CPU. Renut's resolves never reach guest memory.
- **Fix:** all of those resolves are made inside `sub_824879D8`. `GameBuildComposite_hook` (`d3d/hooks/draw.cpp`)
  marks the thread, and each resolve inside is read back at once (render thread drained, GPU waited) and written to
  the destination's guest memory, tiled 8_8_8_8 (`WriteResolveToGuestLocked`, `render/draw.cpp`). Key
  `ncaa_renut_composite_readback` (default on). It stalls only during loading. Other formats are logged and skipped.
  After it the compressed field textures hold data in a capture.

### Black lighting: constants set inline in the ring (2026-12-03)

- **Seen:** with the textures filled, the field draw still wrote black: vertex `c192`-`c207` and pixel `c204`-`c207`
  were zero in the bound constants and in the device's shadow. A temporary packet log in the emulated GPU showed them
  arriving in `SET_SHADER_CONSTANTS` packets.
- **Cause (game-specific):** `sub_82468ED8(entry, data, count)` takes the start register and the stages from a table
  (`0x83E92824`), opens that packet in the ring (`0x82468680`) and copies the values into it.
- **Fix:** `GpuSetShaderConstants_hook` (`d3d/hooks/state.cpp`) copies the values into the device and marks them
  pending, after the original.
- **After it** (PC, D3D12 and the run `r_light2`): players, crowd, referees, jerseys of the visiting side and the near
  field are lit.
- **Still wrong** at that point: the far field was black and Alabama's crimson home jerseys drew black (both below).
- Not the cause: `0x8246D0C0` also writes `LOAD_ALU_CONSTANT` (shader constant blocks), but only from the game's own
  draw preparation, which Renut replaces; the shaders' literals (registers 240-255) are Renut's own job.

### Black far field: the composite textures' lower mip levels (2026-12-03)

- **Seen:** the field past about the 30-yard line was nearly black with a sharp edge. In a D3D12 capture the field
  albedo (1024x2048 BC1) had a correct level 0, level 1 partly zero and levels 2-6 zero.
- **Cause:** `sub_824879D8` resolves level 0 and then each lower mip level of the composite texture, and the CPU
  compresses every one. Only level 0 was written back to guest memory.
- **Renut behaviour behind it (not game-specific, for the Step 11 handoff):** a resolve destination has one host mip
  level, and the colour resolve paths write subresource 0 whatever `dest_level` is, so a level-N resolve lands in the
  top-left corner of host level 0.
- **Fix:** every level resolved inside the composite function is read back right after its resolve, from the corner of
  host level 0, into that level's place in guest memory (packed mip tail included).
- **After it** (PC, D3D12, run `r_mipfix2`): the field is green to the far end zone, and the home jerseys draw
  crimson in the intro close-up.

### Missing players: engine-owned constants in command buffers (2026-12-03)

- **Seen:** in the normal gameplay camera only shadows and markers drew where the field players stand. In a capture
  about 900 draws of the scene pass put every vertex at `(0,0,0,0)`: bones (`c0`-`c151`) and camera (`c156`-`c159`)
  were zero.
- **Found with temporary logging:** every draw replayed from a command buffer had a blank camera, marked as set by the
  recording. The engine loads these constants only on the running device (`0x82468FA0`, never while recording).
- **Cause:** BeginCommandBuffer with no inherit tags marks every float constant group pending, so Renut treats the
  recording device's blank ones as the buffer's own and puts them over the running device's at each replay. On the
  console D3D leaves the engine's registers alone.
- **Fix:** the groups set through the engine's two setters are remembered and left unmarked at BeginCommandBuffer, so
  replays inherit them (`hooks/state.cpp`, `hooks/device.cpp`). A D3D constant set inside the recording still marks
  its own groups. Key `ncaa_renut_engine_constants_inherited` (default on). Inferred, not read from D3D: that the
  console's D3D holds these registers as GPU-owned.
- **After it** (PC, D3D12, run `r_own`): players draw in gameplay and the stadium video screens show the game.

### Delta layout guard: the engine's constants lose their marks (2026-12-03)

- **Seen:** the guard tripped on vertex group 52 (`c208`-`c211`), which turned the marked deltas off.
- **Cause (game-specific):** at the trip the device's pending word had every group marked except `c156`-`c211`: the
  game's D3D code clears the marks of the registers it holds as the GPU's own, after the engine has loaded them.
- **Fix:** the engine setters' marks are kept apart too and put back into the device just before a capture reads them
  (`NcaaRestoreEngineMarks`, `hooks/state.cpp`, called from `CaptureDelta`). The layout in `d3d.h` was right.
- **After it** (run `r_guard3`): "1024 clean looks (122273 marked groups, 36537 changed, every change marked)".

### Scorebug: the D3D12 layer's stencil reference was always 0 (2026-12-03)

- **Seen:** the visiting team's half of the scorebug was blank, stray digit strips hung below it, and menu panels
  overlapped.
- **Found in a capture:** the HUD clips with stencil masks, and every masked draw had reference 0 on a buffer cleared
  to 0, although the game sets references 1, 3, 7, 15 and 255.
- **Cause (not game-specific, for the Step 11 handoff):** `plume_d3d12.cpp` never assigned the graphics pipeline's
  `stencilRef` from `desc.stencilReference`. Vulkan and deko3d take it from the description, so the Switch was not
  affected.
- **Fix:** that one assignment. **After it** (run `r_hud`): both teams, score, quarter, clock and down draw.

Runs before this note that name no backend used D3D12 (`renut_gpu_backend`'s default); some earlier text here and in the
progress log calls them Vulkan.

### Still to check on PC (2026-12-03)

- The overhead play-call view once showed white stadium areas; the runs after the player fix did not. To confirm.
- A Vulkan run since these fixes.

RenderDoc on this PC (GeForce GTX 660 Ti, RenderDoc 1.46): under its Vulkan layer the game loses the device a few
seconds after boot and the captures do not replay (the same run without RenderDoc has no loss), so captures are taken
on D3D12: `tools/run_pc_rdc.ps1 -Backend d3d12`. Fixed in the tools on the way: the run was never stopped (`$game`
was the `-Game` parameter), the Vulkan layer was not enabled for a portable RenderDoc, `rdc_run.ps1` did not quote a
script path with a space, and `rdc_event.py` printed no state for D3D12. RenderDoc's first start showed its analytics
prompt, which blocks the capture script: opted out in `%APPDATA%\qrenderdoc\UI.config`.

### Another recomp of this executable

- [LegendaryDoors/NCAAFootball14Recomp](https://github.com/LegendaryDoors/NCAAFootball14Recomp) (BSD-3-Clause, PC,
  emulated GPU, its own ReXGlue fork), read on the web only, nothing taken yet. Its `default.xex` SHA-1
  (`f2d268ae652c92bb5650a7d9c2d227f325a409c7`) is ours.
- It carries a **game fix** to keep in mind: a mascot game can reach pregame before a queued in-game service request
  is drained; it defers the loading transition while draining (`0x82836FD0` start, `0x82837750` drain, `0x824F9EA8`
  transition). Also generated function lists that could be compared with ours.

## To bring in at Step 3 (user's pointer, 2026-12-03)

- Shader variant predictor and compressed DKSH cache (version 2):
  `docs/shader-variant-predictor.md` in ChanseyIsTheBest/renut_nx_ultimate_base (base ports 509 and 510; newer than the
  local base copy). Tools `deko3d_variant_predict.py`, `deko3d_variant_cache.py`, `deko3d_dksh_dict.py`, and the NRO's
  version 2 reader in `banjo_renut_deko3d.cpp`. Needs a sample pipeline list from a console play, score cuts calibrated
  per game, and a dictionary trained on this port's cache. The NRO must have the version 2 reader before any release
  compresses. The user approved downloading the tools needed.

## Shader prediction run (2026-12-06)

- Tools fetched from the base repo's main branch into `out\predictor_dl` and copied into `tools/` (the older
  `deko3d_variant_cache.py` is kept in `out\tools_backup_variant`). The newer cache tool says tag `bnx6`; our NRO's
  `kCacheTag` and our uam build are `bnx4`, so `TAG` in the tool was set back to `bnx4` (a `bnx6` cache would be
  ignored by this NRO). The NRO already has the version 2 (zstd dictionary) reader.
- Sample: the 12052026-2012 console list (598 records, 150 of the 379 pixel shaders drawn; the recorded cache has 883
  variants, 4.5 MB). Predicted 9,232 pipelines. Cuts (not calibrated for this game; ssasr-nx's numbers): score 0.0908
  -> 2,883 stage variants, 0.02 -> 5,901, 0.0063 -> 6,697. Used 0.0063 with `--shipped-only --code-copy 4:6
  --res-copies --res-odd-heights`. (`--code-copy 4:6` found 0 pairs: this game has no such fetch pairs.)
- Result: `out\predict\deko3d_shaders_predicted.bin`, 7,015 variants (the recorded 883 kept), 6.1 MB, version 2,
  dictionary trained on the recorded cache (4.8x, only 883 samples), 0 failed.
- Not done yet: calibration of the cuts (needs a second, wider play list), a dictionary trained on the bigger cache,
  and the pack's effect on the console (compiles, hitches, fps).
- The release shader package `deko3d_glsl.bin` must be on the card beside the NRO (see the progress log).

## PC toolchain (this machine)

`tools/pc_env.bat` expected VS 18 Build Tools, `C:\Python314` and MSYS2 clang64. Here: VS 2026 Build Tools installed
for this port (winget), LLVM 23.1.5 (`C:\Program Files\LLVM`), Python 3.15.2 with `xxhash` 4.1.0 and `Pillow` 13.0.0
installed for it (Python 3.10, the default, cannot run the base's tools).

## The `cache:` drive (2026-12-03)

The game writes to the console's utility drive (`cache:\xml`, `tempxml\play00001.xml`, `highlight`, `video`,
`mcache`) and the SDK mounts none, so every one failed. The app now mounts a writable folder, `utility` under the
cache root, as `cache:` before the game starts (`renut_app.h`, `MountCacheDrive`; key `ncaa_cache_drive`, default
true). It has its own mount path: the SDK's `NullDevice` on `\Device\Harddisk0` is registered first and would answer
any path below it. Not yet run.

## Built-pointer scan (2026-12-03)

`python tools/built_ptr_scan.py` after the latest codegen: 0 candidates (138185 functions registered, 87523 `.pdata`
functions). Nothing to add to `app/overrides.toml`.

## Web installer (2026-12-03)

- `E:/xbox360/NCAA14/installer`, its own local git, made from the base's installer template (user's request: start it
  beside the build). The user's name for the project and its output files is `nxcaa2014` (code and folder names stay):
  package `switch/nxcaa2014/`, NRO `nxcaa2014.nro`, the player's settings file `nxcaa2014.toml`.
- No packing, re-encodes or DLC yet (Step 8 measures them). Own icon, no game artwork.
- Shaders: `tools/ncaa_shader_files.py` writes the records (`out/ncaa_shader_files.json`): 601 shaders in 182 records
  (168 zlib, 14 raw), 984 KB read, from `qkl_boot.AST` and `qkl_misc.AST`. The page's own reader (`lib/sources.js`
  under Node 20) finds all 601.
- `py/` and `release/shader_common.h` are this port's (`tools/sync_from_base.py --base <port>`). Still to check once
  the Switch shaders exist: that `wasm/renut_hlsl` (built from the base) translates as this port's translator does
  (`test/full_node.mjs --native-glsl`); if not, it needs Emscripten 6.0.11 to rebuild.
- Waits for: the NRO (`-DBANJO_RENUT_RELEASE_SHADERS=ON`), a pipeline list, then `tools/make_release.py` and the tests.

## Switch build preparation (2026-12-03; nothing built yet)

- `tools/build_switch.bat` and `tools/switch_shaders.ps1` use this PC's Python (`PYTHON_DIR`, default
  `%LOCALAPPDATA%\Programs\Python\Python315`). The build also copies `renut.nro` to `nxcaa2014.nro`.
- `tools/deko3d_build_tools.sh`: this devkitPro has no MSYS2 clang64, so it uses the MinGW GCC of `MINGW_BIN`; with no
  SPIRV-Cross source, it takes the prebuilt `spirv-cross.exe` that RenderDoc ships (`SPIRV_CROSS_EXE`).
- NRO metadata: title "NCAA Football 14", author digdat0, version 0.1.0, icon
  `tools/switch/icon/nxcaa2014_icon.jpg` (own drawing, no game art).
- The settings file beside the NRO is `nxcaa2014.toml` (`renut_app.h`, only with `KATAMARI_BUILTIN_CONFIG`). The
  built-in configs it names do not exist for this game: they are written at Step 10. Test builds read a full
  `renut.toml`.


## Step 2: the register convention checked on this game (2026-12-03)

- Entry census (`tools/cc_entry_census.py`): 137,836 functions, 72,482 reached through pointers. One function reads
  scratch vectors on entry: `sub_82482098` (v61 stored on the path that skips its load; v62 and v63 built lane by lane
  from their old values). Listed in `app/config/scratch_vectors_read_on_entry.txt`, so `reg_liveness.py` keeps them
  live at every indirect call (takes effect at the next post-codegen; there are no machine copies yet).
- Exit census (`tools/cc_exit_census.py`, `tools/cc_exit_reads.py`): 104,881 indirect call sites. The first run flagged
  66, from three forms the census did not know and that read nothing of the flagged register: `vslo128` and `vrfip128`
  (the generated code writes the whole destination from the sources) and `nand` (unknown to `reg_liveness.defuse`,
  which then answers "reads everything"). With those added to the census: 9 sites, all r0 read by the debug trap
  `twi 31,r0,22`, which only logs. Verdict: value-independent; `SASRT_REG_LIVENESS_EXIT_ABI` and `_HOOKS_ABI` stay on.

## deko3d shader tools and package (2026-12-03)

- `uam` 1.1.0 built here with MinGW GCC. All 601 of the game's shaders compile for deko3d: 222 vertex (DKSH median
  3,328 bytes, largest 24,832) and 379 pixel (median 5,376, largest 315,392); 0 failed.
- `tools/run_ryujinx.ps1` points at this PC's emulator with this port's own data folder (keys, bis and settings copied
  from the emulator's portable folder; `switch/nxcaa2014/game_root` is a junction to the extracted disc). Not run yet.

## First Switch build and emulator runs (2026-12-04)

- The NRO (`app/out/switch/nxcaa2014.nro`, 138 MB) built with 2 jobs. One failure: `uam` could not allocate registers
  for `rectangle_list_gs` (error -4), likely because RenderDoc's SPIRV-Cross copies the input arrays into locals.
  `tools/deko3d_host_shader.py` now lowers those copies for a geometry shader `uam` refuses (others unchanged).
- Emulator setup, this PC: no console firmware, so the menu's request for the system's shared font stopped Ryujinx:
  new key `menu_console_fonts` (default true), false in emulator tests. Ryujinx's "Dummy" audio backend released
  audout buffers at once, the audio thread spun and the game submitted nothing: the intro froze on its first frame.
  This port's emulator copy uses SDL3 at volume 0.
- Guest fault at boot (about 99 s): `sub_8247E128` does `lwz r9,-4(r9)` with r9 = 0 (the last element of an empty
  array). The Switch form of D-form addresses (base + register + displacement in 64 bits) lands below the window.
  `sdk/src/core/guest_memory_switch.cpp` maps 64 KB of zeros below it. Not game specific: a handoff candidate.
- The instruction forms self-check reports 233 of 45,134 `FmaddsSingle` results one single-precision step off in
  Ryujinx here. This PC's CPU (i7-3930K) has no FMA, the likely reason; to be confirmed on the console.
- Run emu4 (330 s): intro movies, title, favorite team, main menu and a mode's loading screens, pictures as the PC's.
- Run emu5 (about 7.5 min): attract-mode 3D plays correctly; title, main menu, team select, exhibition settings,
  loading. It ended while the match loaded (run emu8 the same way, about 7 min).
- Cause of that end: with no firmware Ryujinx reports no HOS version, so libnx sends GPU work through the pre-4.0
  `SubmitGpfifo` ioctl, which refuses more than 512 gpfifo entries (result 0x559) while the channel queues up to
  2048. plume now sends a longer submission in parts (`__wrap_nvioctlChannel_SubmitGpfifo`). A console at HOS 4.0 or
  later uses another ioctl. The fault reporter also asked for the error info when there was no error notification,
  and that ioctl (0x80804816) is not in Ryujinx; it now asks only when there is one.
- Runs emu6 and emu7, after the emu5 crash: the title screen drawn, Start not accepted. emu8, the same script with
  `renut/cache` set aside (`renut_cache_after_crash` on the emulator SD): menus and loading reached. Suspected: the
  utility cache a crashed run leaves behind blocks the title. To be reproduced with the cache emu8 left.
- emu9 (fixed build, the cache emu8 left): the title, no button accepted for the rest of the 10 minutes. emu10 (same
  build and script, that cache set aside): menus, exhibition, the match loading screen up to "Press A to continue"
  (426 s), where the run was cut off with the session that started it. Reproduced three times (emu6, emu7, emu9)
  against three passes without a leftover (emu5, emu8, emu10): a utility cache left by an earlier run blocks the
  title. Every emulator run is ended from outside, as a console session closed from HOME is. Not fixed yet.
- The submit split has not been seen to trigger yet (no "pre-4.0 ioctl" line in emu10), so it is not verified.

## First console play (2026-12-04)

The user's run of the NRO of commit 4081af32 (handheld, CPU 1785 MHz, GPU 921.6, memory 1600; logs kept outside
the repo, `LOGS 12042026-0733`): boots, menus, an exhibition game, no crash.

- **Frame rate:** 10 s reports in play 28-45 fps; render thread busy 10-16 ms a frame, GPU 15-34 ms; total CPU about
  300 % of 400 %. Stack sampling was off, so the game thread's share is not broken down yet.
- **Shader compiles:** the DKSH cache loaded 0 variants (no file found at launch) and the run made 578, 235 of them
  with a draw waiting (59 s in all).
- **Seen by the user:** patches of the field black, no jersey numbers or names, helmet facemasks missing. PC (D3D12)
  draws the field and numbers.
- **Likely cause (from the code, not yet shown in a capture or a run):** `WriteResolveToGuestLocked` copies the
  resolve destination, but on deko3d `banjo_deko3d_color_handover` may leave a whole level-0 resolve in the target's
  image, so the copy reads a destination never written. D3D12 has no hand-over. The log shows the level-0 write-backs
  made.
- **Change:** the write-back draws a handed-over destination first (`MaterialiseLocked`). Not verified yet. On the
  earlier NRO, `banjo_deko3d_color_handover = false` should show the same cure. Whether the facemasks share this
  cause is not known.
- **Leftover utility cache:** the cache: folder is now emptied at every launch (`ncaa_cache_drive_keep = true` keeps
  it). In-game replays saved there go with it. Not verified yet.

### Emulator runs of the new NRO (2026-12-04)

- emu11-emu13 (the two fixes; Ryujinx): the utility drive held 7 entries before emu11 and 0 when mounted, and the
  title took input afterwards (emu12, emu13). emu11 stayed at the title: its one START came before the prompt.
- emu12 and emu13 played the Nike skills drills for some minutes (the first controlled play in the emulator), no GPU
  fault or critical line in emu12's log. Composite write-backs there include mip levels 0-3 of a 256x512 texture.
- emu13 close-up (702 s): crimson jersey numbers draw; the helmet facemask bars are MISSING (only the chinstrap; an
  earlier note here said they drew, which a zoom showed to be wrong). The numbers on the white practice backs look
  faint; PC shows faint white-jersey numbers too. No run of the earlier NRO reached this scene, so this is not a
  before/after.

### Second console run (2026-12-04)

NRO of commit 2628f510 (logs `LOGS 12042026-0848`; handheld, CPU 1785, GPU 921.6, memory 1600).

- **User:** the black field is fixed (confirms the hand-over cause and `MaterialiseLocked`). Facemasks still missing.
  The stadium crowd flickers strongly ("like light in a mirror"); the user also sees it in Ryujinx.
- fps mostly 33-37 (range 15-60); render 10-16 ms; GPU 16-41 ms. DKSH cache loaded 581 variants; 100 compiles, 6 with
  a draw waiting (2.7 s). Busiest threads: two guest threads about 60-67 %, render about 46 %, XMA about 13 %.
- The cache: drive reported "could not all be removed: I/O error"; removal now goes entry by entry and names what stays.
- **Facemask, PC side** (D3D12 capture of a quarterback close-up): the bars are painted by an ordinary opaque indexed
  draw of 7080 indices (vs_c5ab1b2272004aff / ps_122d40ac9a02ba85; depth Less with write, cull back, blend off; PS
  textures a 512x512 outline map and the 1024x1024 R32F shadow map). It is not an alpha-to-coverage draw.
- **Title lock, still open:** two later emulator runs (emu11, emu14) never left the title, one with three STARTs while
  "PRESS START" was up, so the leftover cache may not be the whole explanation. Not seen on the console. emu15 did
  the same; emu16 (START held 0.6-1.5 s, pressed repeatedly) got through. Cause unknown.
- **Facemask in the emulator:** the attract demo draws them (grey and white masks); the Nike skills drill does not
  (emu13 and emu16, several helmets, close). The facemask pixel shader above always writes alpha 1, so texture alpha
  cannot hide those bars. Neither console log shows a failed shader compile. The PC has not yet been captured in the
  drill.
- **RenderDoc on Ryujinx (Vulkan):** each host capture holds only presentation and UI work (about 48 actions); the
  guest scene's draws are not in it, and consecutive captures repeat the same guest frame. For the draws of a Ryujinx
  moment use `banjo_renut_diag_draw_log_s` / `_until_s` / `_every`; for flicker use `banjo_captura_rafaga`.

### Facemask and title follow-up (2026-12-04)

- **PC drill:** the D3D12 capture of the same Nike drill draws the ball carrier's facemask, so the loss is specific to
  deko3d. The drill's mask pieces are two other shader pairs, vs_91669c69ae092a14 / ps_d81e24be3e080a93 (186 indices)
  and vs_231a50e39edb7389 / ps_c421bcd41e14350a (576 indices, two vertex streams), with the depth, cull and blend state
  of the jersey draws.
- **Emulator draw log (emu17):** both pairs are issued in the scene pass at the same sizes (the 576-index mesh 21 times
  a frame) with that state. The loss is after the draw call: shader, constants or vertex data.
- **Reading the optimised GLSL** of vs_231a50 showed no difference in meaning from the unoptimised one. The mask pieces
  take its rigid path (`v[154].x > 0`: one bone, chosen by that constant).
- **Cache drive:** the entry-by-entry removal works in the emulator ("7 entries of the last run, 0 could not be
  removed").
- **Title lock:** about half of the emulator runs ignore Start for good, with the same timing as runs that pass; the
  attract loop keeps running. `tools/run_ryujinx.ps1 -TitleCheck 335` stops such a run early (exit 6) so it can be
  retried (`tools/ncaa_title_check.py`).
- **Run length** (from emu20's captures, app seconds): boot logos to 57, LOADING 69-106, intro and attract demo to
  230, title 242, Start accepted 246, main menu 267, Nike drill loading 317-375, tutorial 443, close shots of players
  at about 577 and 634-647. Shorter drill run: `out/emu_tomls/drill_fast.toml` with
  `-Seconds 620 -TitleCheck 300` (check window now 262-278; it reads emu19 as stuck and emu17 / emu20 as passed). It
  drops a stray Start that opened the pause menu and presses A every 11 s in the drill. Not yet run.
- **Shader experiments need no rebuild:** a version 1 `deko3d_glsl.bin` beside the NRO is read before the built-in one
  (`banjo_renut_deko3d.cpp`, Open).
- **Facemask experiment 2 (emu21):** the cage draw's pixel shader painted magenta without discard, its depth halved.
  Small magenta clusters (about 35 pixels in a frame) show on the helmets of distant players; in emu17's draw log that
  pixel shader is used by this draw only (134 of 134 lines). So the draw does reach the screen. This run's drill loaded
  late (about 530 s) and showed no close view, so whether the whole cage rasterises, or only parts, is not yet known.
  Next: the same package with a close view; then split pixel shader (discard, output) from depth.
- **The intro can be skipped (emu22):** Start every 5 s while the first loading screen ends shows the title at about
  93 s and the main menu at 112 s (before: 242 and 267 s). Presses from 131 s on were too late: the video had begun.
  `out/emu_tomls/drill_fast.toml` now uses this, with `-Seconds 580 -TitleCheck 180 -TitleFrom 120 -TitleTo 155`.
  emu23 confirmed it: drill at 256 s, close views from 300 s, whole run 580 s.
- **Facemask experiment 2, close views (emu23):** the magenta cage draw is a solid patch about 13 px wide on a 44 px
  helmet. The PC capture (`tools/rdc_screenbox.py`, event 570) puts the same draw's vertices in a 15 x 10 px box inside a
  48 px helmet shell, so the emulator's geometry has the right size. The fault is in the pixel shader or the depth test.
  Experiment 3 (emu24): depth unchanged, each discard of `ps_C421BCD41E14350A` painted its own colour (vertex kill
  cyan, early alpha test yellow, late alpha test green, blend skip orange, surviving pixels blue). Result: no test
  colour on any helmet.
- **Correction: experiments 1-3 aimed at the wrong draw.** The PC snapshots had gone from event 552 straight to 570,
  skipping 556 and 562. Saved after each draw (`out/rdc/drill3c`), the grey cage is added by **event 562**
  (1200 indices, `vs_91D2ADDDEB7642F0` / `ps_DC1DCE1FD3E4D83D`); 570 (`vs_231A50` / `ps_C421`) adds only a small mouth
  detail. The emulator issues 562's pair too (draw log, 134 lines). Experiment 4 (emu25): that pixel shader's
  discards painted (vertex kill cyan, alpha test green, blend skip blue, survivors magenta), and its vertex shader
  pulls depth halfway to the near plane in the right half of the screen only.
- **Facemask cause found (2026-12-04):** experiment 4 left no pixel in any colour, in either half of the screen: the
  cage never rasterised. PC event 562's vertex declaration has positions, normals, texture coordinates and blend
  indices but **no blend weights**. On D3D12 the weights come from Renut's zero stream, (0, 0, 0, 1) with
  `keflings_renut_missing_input_w1`, which skins the cage wholly to the bone in the fourth index. On deko3d that stream
  is on vertex buffer 16, and deko3d has 0-15 only (the base's own note on `asura_deko3d_vtx_slot_bound`: the value
  never arrives): all weights read 0 and every vertex collapses.
- **Fix:** plume deko3d `zeroStreamAlias` (`banjo_deko3d_zero_stream`, default true): a pipeline that reads the zero
  stream fetches it through the highest buffer index its layout leaves free, at stride 0; the command list binds the
  stream's range there before the draw and puts the caller's range back afterwards. It applies to every draw with an
  input its declaration lacks, so other meshes may change too (toward what D3D12 draws).
- **Verified in the emulator (emu27):** the grey cages draw on close players in the Nike drill.
- **Build trap:** a shader package restored by copying keeps its older date, and ninja then keeps the object built from
  the newer experimental one (emu26 still had experiment 1's magenta sleeves). Touch
  `app/out/renut_switch/deko3d_glsl_switch.cpp` after restoring a package. Experiments now go beside the NRO instead.
- **Crowd flicker, first look (2026-12-04):** the attract demo's football footage is pre-rendered video, not the game
  drawing a stadium: D3D12 captures of those moments (`out/pc_runs/crowd_pcrdc`) have 35 actions and 21 draws, whole
  scenes included. (So the facemasks "drawn in the attract demo" above were video too.) A crowd seen flickering there
  is the footage or its decoding. In 90-frame recordings on the emulator the sharp stadium shot is dense one-pixel
  detail that changes strongly whenever the camera moves; stills look like the PC's. Not yet examined: the live crowd
  in an Exhibition game (the older PC script in `out/pc_runs/exh2` reaches a stadium at about 150-230 s). Waiting for
  the user to say where the console flicker was seen.
- **Crowd flicker reproduced on PC (2026-12-04).** The user: during play only the fans, all at once, flash whitish.
  A PC Exhibition run (`out/pc_runs/exh_script.txt` as `--input_script`; the play-call screen with a still camera at
  about 176-188 s) recorded from 181 s (`out/pc_runs/exh3vid`): the stands' mean brightness cycles every few frames
  and only the fans' pixels change; in the bright frames the crimson shirts turn white-grey. So the fault is in code
  the two back ends share, not in deko3d.
  - **Cause** (RenderDoc, PC): the crowd is drawn from a 2048x256 sprite sheet drawn again every frame, and the game
    resolves it into mip levels 0-3. Renut made a colour resolve destination with one level and wrote the lower levels
    into the top-left corner of level 0 (the capture: four `CopyTextureRegion` into subresource 0 at 0,0), over the
    full-size fans.
  - **Fix** (`ncaa_renut_resolve_mips`, on): the first resolve into a lower level makes the destination again with the
    guest's mip chain (`ResolveLevelsLocked`), keeping level 0; later ones copy into their level. A plain copy only
    (single-sampled, same format); anything else is left out and logged. The first build crashed: `Retire` takes the
    old image out of the page map, and looking the page up afterwards made an empty entry that `ResolvedAlias` read.
  - **Checked on PC**: a full Exhibition run; 32 destinations made again once or a few times, none left out. On the
    play-call screen (`out/pc_runs/exh6vid`, from 172 s) the stands' mean brightness only drifts with the slow camera
    (steps of 0.1), where the unfixed run swung 3-4 units in a 4-frame cycle. Not yet checked on deko3d or the console.
  - **Emulator (2026-12-04, emu29, the NRO of d8e769de, SHA256 234d51fb...)**: Exhibition into downs; the same path
    runs on deko3d (35 "made again" lines, none left out). Captures 6 s apart cannot show a strobe, so the picture
    itself waits for the console. The NRO is staged in `E:\xbox360\NCAA14\out\console_test` (the one before it:
    `out/console_nro_prev/nxcaa2014_343caeb5.nro`), its ELF in `E:\xbox360\NCAA14\out\console_symbols\234d51fb`,
    its `renut.toml` with `switch_profile_stacks = true`.
  - In Ryujinx the instruction forms self-check reports 233 of 45134 `FmaddsSingle` results one unit off; the console
    logs report all 45134 as expected, so that is the emulator's arithmetic.
  - Still open, a different path: "resolve into ... kept in format 11 (source format 20) not drawn (level 1..)".
  - For the handoff (step 11): shared Renut code, so other ports have it.
- **Build time (2026-12-04).** An msys2 `git` ahead on the machine's PATH made the build stamp's `git status`, run on
  every build, take 11.6 s (Git for Windows: 2.6 s; one Switch log shows that step at 273 s under load). The build
  scripts now put Git for Windows first. PC: nothing changed 7 s, a renderer edit about 17 s; a change to the
  generated `renut_pch.h` recompiles all the game code (13.6 min).
- **Performance, where it starts (2026-12-04).** From the user's console run of build 4081af32
  (`E:\NXCAA2014LOGS\LOGS 12042026-0848`), overclocked for most of it (CPU 1785 MHz, GPU 921.6 MHz, memory 1600 MHz),
  no sampling:
  - gameplay 10 s windows between about 25 and 44 fps;
  - CPU about 285-315 % of 400 %; the busiest threads two game threads (`XT@82FFA450#E76` 63-81 %,
    `XT@82FFA450#B50` 45-81 %), the render thread (41-50 %, core 1), a third game thread (23-42 %), XMA about 15-20 %;
  - render thread busy 9-20 ms a frame, GPU 16-34 ms a frame, so the GPU is a large share too even at that clock.
  - No game function has a machine copy yet (`app/src/cpu/hot/localized*.txt` and `hand.txt` list nothing). Order, by
    `docs/optimising-functions.md`: machine copies from any sampled session (Ryujinx first, `exh_sample.toml`), then a
    sampled console run to see what limits the frame there; hand-written natives only from that.
- **Open: helmet colour, intermittent.** In some emulator runs the helmet shells look pale grey-pink (emu24, emu25,
  emu27), in others deep crimson like the PC (emu20, emu21, emu23, emu26, emu28, rdc_helm). It lasts the whole run.
  Not caused by the facemask fix. The shader packages do not decide it: emu28 (only `vs_231A50E39EDB7389`
  unoptimised) was crimson and seemed to point at that shader, but rdc_helm, the same NRO and package as the pale
  emu27, was crimson too. The logs of pale and crimson runs show no message that separates them. Guess, not tested:
  something built once at load (a reflection map) differs from run to run. Not reported from the console. To
  continue: capture or draw-log a run that is pale.

### Performance: console profile and machine copies (2026-12-04)

- **Crowd fix confirmed on the console** by the user.
- **Console profile** (`E:\NXCAA2014LOGS\LOGS 12042026-1531`, build d8e769de2c, stack sampling on, stock clocks: CPU
  1020, GPU 460.8, memory 1331.2 MHz in 68 of 69 reports). This is the "before" measurement. Gameplay (57 windows):
  26.8 fps mean (20.4-33.4), CPU 331 % of 400 %. Two threads `XT@82FFA450#B12` 140.8 % together, the render thread
  group 61 % (main render about 46 %, core 1), `#EB8` 42 %, `#AAE` 42 %, `#E8C` 21 %, XMA 10 %. Frames 34.5-53 ms,
  render thread busy 12.6-23.8 ms, GPU 18-36 ms. No single limit: some windows are near GPU-bound.
- **Heaviest functions:** `sub_82BBCF00` 22.7 % of `#EB8`; render thread `FastDrawLocked` 15.9 %,
  `PushFloatConstants` 8.4 %, `record::Play` 6.5 %, `FillTextures` 5.7 %. `#B12` and `#AAE` are flat (top function
  2.6 % and 4.4 %).
- **Machine copies** (`app/src/cpu/hot/localized_bulk.txt`): 538 from the emulator run emu30, then 1,948 added from
  the console profile (any sampled function of 40 instructions or more, `tools/switch_hot_bulk.py --min-samples 1`):
  2,486. `BANJO_HOT_SHARD_COUNT` 12 -> 48 (about 130 MB of C++; 11 MB a shard at 12 would need about 4 GB a compile).
- **PC build** with the 2,486 copies: 1,679 s at 6 jobs.
- **Tool fix:** `tools/run_pc_verify.ps1` gave the game every key twice (`$extra` is `$Extra`, PowerShell ignores
  case), so CLI11 stopped at the first repeat. For the handoff.
- **Every-call verify** (`verify1`, `verify2`): 143 million calls compared, 0 differences, but both runs sat on the
  loading screen before the title from about 160 s on and reached only 1,008 copies. Not examined; the same build
  without `banjo_cpu_verify` plays.
- **Guard runs in gameplay:** `copies_plain` (default guard) and `copies_guard`
  (`banjo_hot_guard_calls=4000`, `period=16`) reach live downs and look right: 2,234 copies reached, 41.4 million calls
  compared, 60.5 million not comparable. Differences:
  - 14 copies: one stored byte 0x7f against 0xff at the top of a float, the sign of a NaN (the guard already takes
    that as the same in registers). Kept.
  - `831D52D8` (1 ulp in a global, both runs), its neighbour `831D5520` (stops before comparable, stores 1-2 ulp
    apart) and `83B95D10` (v1 on return about 1.9 times apart, once): cause not examined; taken off the list with
    `# out:` lines. 2,483 copies.
- **Regenerated** with the 2,483 copies (full `post_codegen.py`, 4,501 s): "2483 copies in 48 shards", no warnings. The
  PC was not rebuilt for the three removals.
- **Switch NRO** with the copies in place: sha256 `f05679a1b13ace81...`, 156,312,928 bytes (before: 144,725,344), build
  stamp 64f2825698; ELF in `out\console_symbols\f05679a1\`. Compiled partly beside another port's build (the user's
  choice). Emulator run `copies_exh` (780 s, sampled Exhibition): kickoff and live downs to 1st quarter 4:08, no crash,
  captures look right; the only error lines are the emulator's known instruction-forms self-check ones.
- **Staged** for the console in `E:\xbox360\NCAA14\out\console_test\switch\nxcaa2014\` with the profiling `renut.toml`;
  the previous NRO is `out\console_nro_prev\nxcaa2014_234d51fb.nro`.

### Console profile with the machine copies (2026-12-05)

`E:\NXCAA2014LOGS\LOGS 12052026-0754`, build 64f2825698, the same clocks, no error lines in the log. Compared with
LOGS 12042026-1531 (no copies). Two separate hand-played sessions, **not a controlled A/B**. Gameplay windows: CPU total
250 % or more, 18-36 fps (60 old, 69 new).

| | before | after |
|---|---|---|
| fps, mean of the profile windows | 27.1 | 28.4 |
| CPU ms per game frame, all threads | 122.1 | 116.5 (-4.5 %) |
| frames over 45 ms per 10 s window | 71 | 57 |
| audio requests without data per 10 s | 228 | 196 (of about 1,820 blocks) |
| render thread CPU ms per frame (core 1) | 17.7 | 18.6 (3.5 % more draws) |
| GPU ms (Renut's log) | 24.9 | 25.8 |
| draws per frame | 1206 | 1248 |

- At matched draw counts (six bins, 600-1700 draws a frame) the new build is 0.6-2.2 fps faster in every bin.
- The two heaviest guest threads did not gain (28.0 -> 28.2 and 24.0 -> 24.2 ms a frame, with slightly more draws). The
  four others gained 12-17 % (15.3 -> 12.7, 8.0 -> 6.9, 7.7 -> 6.5, 7.5 -> 6.2). Why the two big ones did not: not
  examined.
- **The limit is CPU on cores 0-2:** the six floating guest threads and the render thread alone are about 290 % of those
  300 %. CPU saved on any of them should show as frame rate.
- Largest single items: `FastDrawLocked` 3.7 ms, `sub_82BDD508` 2.8 ms (22 % of its thread), `PushFloatConstants`
  2.2 ms, `FillTextures` 1.3 ms, `sub_8246B6C8` 1.2 ms, `sub_82BE3068` 1.2 ms. The guest threads are otherwise flat.
- PGO + LTO is off in this build. Its gain on its own: no measurement found in the base's docs (the PGO figures there
  compare other changes, each side with PGO).
- The comparison script: `E:\xbox360\NCAA14\out\console_symbols\prof_ab.py` (thread, kind and function ms per frame).
- **Next:** pixel-identical renderer work (the three functions above) and the gate for `sub_82BDD508`; one PGO + LTO
  cycle after the sources settle, when the user says.

### Audio stutter (2026-12-05, the user: "Audio stutters badly")

**Measured** (LOGS 12052026-0754): in gameplay about one audio request in nine found nothing queued (up to 403 of
about 2,000 in a 10 s window). The game's frames are asked for at 187.5 Hz; it did not render them in time.

**Cause, from the profile** (the console confirms or not):
- XAudio2's engine threads (starts `0x83036DA8`, supervisor, and `0x83036E08`, peon) ran at the game threads' 0x3B.
  The base raises XAudio's engine threads, but by another title's addresses (`cpu/banjo_xaudio_native.cpp`, not built
  here). The Audio Worker spent about 73 % of its time in the render callback (`sub_8303B420`), waiting for the engine.
- The game's own mixer (a thread started through `0x82FFA450` like many others; it kicks the XMA contexts) used about
  36 % of a core, at 0x3B on three cores that were about full.

**Change** (commit 1d0cc8fc, priorities only, no thread moved to another core):
- `app/src/ncaa_audio.cpp`, `ncaa_xaudio_priority` (on): the two XAudio threads at `banjo_system_core_mixer_priority`
  (0x2D).
- SDK, `audio_xma_kicker_priority` (0x3A; 0 = off): a thread that has kicked XMA contexts 256 times takes that
  priority. In the emulator it was the mixer thread (handle F8000140, one of the `0x82FFA450` ones), 114 s into the run.
- Both are for the handoff to the base once the console has judged them.

**Emulator** (`audio2`, 540 s sampled Exhibition, kickoff and downs, captures look right, no fence warning): in the same
stretch of the same script (profile windows 28-48), requests without data went from 43 % (`copies_exh`) to 6 %. A proxy
from two runs, not a console figure.

**The PC crashed** during the first try (`audio1`, about 5 minutes in): Ryujinx logged a GPU fence that did not signal
for 8 s, then the machine stopped without a bugcheck (Kernel-Power 41). The log up to then
(`out\emu_runsudio1_crashed`) shows both changes applied. Cause not established; the re-run was clean. One earlier run
(`emu12`) also has one such fence line, without a crash.

**Staged** in `out\console_test\switch
xcaa2014\`: NRO sha256 `82822f3ba133ea18...`, 156,321,120 bytes (ELF in
`out\console_symbols\82822f3b\`), `renut.toml` (profiling, both changes on) and `renut_audio_off.toml` (the control:
the same with both off; copy it over `renut.toml`). Previous NRO: `out\console_nro_prev
xcaa2014_f05679a1.nro`.
**To judge on the console:** the sound by ear, "requests without data" in `rex_profile.log`, and the frame rate (the
audio now gets its full time, so a few percent of fps may go to it).

**Next speed work** (looked at, not changed): `sub_82BDD508` is the mixer's gain mix (it inlines the mix loops of
`sub_82BBCF00` / `sub_82BBD0F0`; 22 % of the mixer thread). A hand-written NEON version would keep the vector work and
drop the per-store dirty-page bookkeeping; it needs the copy taken off the list and a full
regeneration. `audio_xma_kick_without_lock` (port 120, same frames; blur-nx's console +5.9 % fps) is a candidate for a
console A/B: the mixer thread is seen waiting in `XMAEnableContext` / `XMADisableContext`.

### Register diet (2026-12-05, the user: "Lets invest time into optimizaiton before rebuilding for hour")

Console run `LOGS 12052026-1028` (build 82822f3b, handheld, CPU 1020 / GPU 460.8 MHz): audio fixed (the user; 0 "requests
without data" in gameplay windows). Gameplay 28.6 fps mean (19 profile windows), process CPU 330 %, GPU 23.8 ms and
render thread 16.6 ms a frame (the renderer's 10 s lines): the game is limited by total CPU, about 115 ms of CPU a frame
on all threads, 79 ms of it in guest functions. The top 100 functions are 48 % of it, so no few hand natives can move
it much; a code-generation change that touches every function can.

The three codegen keys left out at the start were audited and turned on: `non_volatile_as_local`, `elide_lr_stores`,
`non_argument_as_local`. Method: a code generation without them and one with them under `out/audit/` (about 60 s each,
no post-codegen passes).

- `tools/non_argument_audit.py` on the code without the keys: ENTRY 490, RET 49, HANDOVER 0; 290 functions kept
  (`non_argument_as_local_keep`).
- Link register: every `mflr` use outside the prologue shape saves and restores it. No app hook reads `ctx.lr` for
  behaviour (a Banjo hook below this image's base, profilers and a log line only).
- `tools/read_before_write.py` on the code with the keys. Fix to the tool: a function ending in `ppc_longjmp(` was
  treated as returning, which made 23 false reports behind the shader compiler's error exits. What remains:
  five reads that do not depend on the value (`subfe rN,rN`, `xor rN,rN,rN`), setjmp and its callers' register snapshot,
  and sub_83D08D00 (a large shader-compiler function; read as correlated branches, not proven).
  sub_830436F0 (v29) and sub_83AF3D98 (v14-v16) read vector registers they do not set: kept in ctx.
- A check the tools did not have (session scratch): helpers that change a saved register without saving it, then
  read_before_write forgetting those at each call. One library: 0x83001000-0x83010000 (sub_8300FAEC reloads every saved
  register from a context block; sub_830092C0 reads r19 / r20 after it): `non_volatile_as_local_exclude`. After it: 0.
- `non_argument_audit.py --with-option`: HANDOVER 60, all of them the 17 setjmp functions' register snapshot (the same
  17 as read_before_write's volatile mode); the codegen's setjmp handling.
- `tools/switch_hot_bulk.py --merge` with the two newest console runs: 92 more localized copies (2,579 lines).

Generator output before the passes: 437.5 MB -> 419.3 MB. The pre-change generated tree is kept in
`out/generated_nodiet`. The speed effect is not measured until the console A/B (previous NRO against the new one).

Built 2026-12-05 13:37: switch check 1,125 switches, 0 truncated / wrong / missed; NRO 143,332,704 bytes (the one
before: 156,321,120). **The emulator check is incomplete:** in the run `diet1` (sampled Exhibition) the PC crashed about
5 minutes in. Its captures up to 270 s (intro movie, loading screens, main menu, team select, the team-ratings loading
screen) match the earlier runs but for one all-white frame at 60 s (not seen in four earlier runs at that time; runs
differ in timing there; not explained). No gameplay was reached.

**The crash:** `nvlddmkm` event 14 at 13:44:34 (5 s after the last capture), then bugcheck `0x133`
(DPC_WATCHDOG_VIOLATION, parameter 1 = 1), dump in `C:\Windows\MEMORY.DMP` (not read: no debugger here). This points at
the NVIDIA driver (GTX 660 Ti, 30.0.14.7381) under Ryujinx; the driver is not proven to be the one that held the
processor. The 8:15 crash of the same day (run `audio1`) left no bugcheck.

**Console run with this build** (`LOGS 12052026-1431`, build `8a49771742+changes`, 14:11-14:30, handheld CPU 1020 / GPU
460.8 / memory 1331.2 MHz; the user: "Game starting to play better"). Against the 10:28 run of the build before it
(`82822f3b`). This is **not a controlled A/B** (two sessions, different play, 19 against 90 gameplay profile windows):

| | 10:28 (before) | 14:31 (register diet) |
|---|---|---|
| fps, mean of gameplay profile windows | 28.63 | 30.29 |
| draws per frame | 1096 | 1252 |
| guest CPU, ms per frame, all threads | 79.2 | 70.6 |
| host CPU, ms per frame, all threads | 36.1 | 38.2 |
| render thread busy / GPU, ms per frame | 16.55 / 23.82 | 18.99 / 25.17 |
| frames over 45 ms per 10 s window | 53.3 | 34.2 |

At matching draw counts (Renut's 10 s lines) fps is 7 to 12 % higher: 600-900 draws 28.1 -> 31.3, 900-1100 27.9 ->
29.9, 1100-1300 25.2 -> 28.1, 1300-1500 24.4 -> 27.4. The render thread costs the same per draw (about 15 us); its
longer time is the extra draws. No error lines, no new kind of warning, no audio request without data, no shader
compiled at run time. The mixer `sub_82BDD508` is unchanged at 3.35 ms a frame (the largest guest function), and the
render thread's largest are `FastDrawLocked` 3.9 ms and `PushFloatConstants` 2.1 ms.

The `[renut] exponent adjust: ... which Renut does not apply` warning is out of date: with
`sasrt_renut_texture_exp_adjust` (on by default) the adjust goes into bits 20-25 of the texture word
(`render/draw.cpp`) and `renutSigns` in `shader_common.h` applies it. It does not explain any picture bug; the message
is to be corrected at the next source change.

## Faded jersey numbers (found and fixed on PC, 2026-12-05)

Console and PC show jersey digits faded or half drawn, worst on white jerseys (user report). PC capture
`out/pc_runs/pc_drill/capture_03_frame9363.rdc`, draw event 225, pixel shader `ps_3f6783c22b9fa3cd`: the digit and
jersey textures are correct, and a digit texel with alpha 0.92 still comes out as jersey white.

Cause: XenosRecomp drops `getGradients` (fetch opcode 18), with `setGradientsH/V` (25, 26), without a message
(`ShaderRecompiler::recompile(const TextureFetchInstruction&, bool)` returns for them). Microcode instruction 34 is
`getGradients r5.__xy <- r0.www`: the screen derivatives of the digit selector, used as `alpha *= 1 - saturate(|dx|+|dy|)`
to hide the seam between two digits. Dropped, `r5.zw` still holds the atlas UV, so the alpha is multiplied by
`1 - (u + v)`: a diagonal fade. The name-letter path has the same form (instruction 65).

Census of the 601 shader containers: `getGradients` in 6 (`ps_00163b49b65a2288`, `ps_217e6bd66b648d19`,
`ps_3f6783c22b9fa3cd`, `ps_831a0505e7cff33b`, `ps_d07824993fe93d18`, `ps_e35c9f5145433740`), `setGradientsH/V` in 3,
`getBCF` in none.

To do (translator source, so after the running build): emit `getGradients` as in the SDK's SPIR-V translator
(x = ddx(src.x), y = ddy(src.x), z = ddx(src.y), w = ddy(src.y)); add gradient registers and gradient sampling for
`useRegGradients`; regenerate the PC and deko3d shaders; compare the same PC frame in RenderDoc.

Not yet looked at: helmets with wrong colours or missing decals (whether any of the six shaders draws them is
unchecked); grainy intro and demo videos with horizontal lines (new in the last two builds; very low priority).

**Fix written (2026-12-05, after the instrumented Switch build; not yet verified):** `shader_recompiler.cpp` emits
`getGradients`, keeps `setGradientsH/V` in `gradH` / `gradV`, and samples 2D pixel fetches with `useRegGradients`
through `tfetch2DGrad` (`shader_common.h`). Translator source, so for the handoff (step 11).

**Verified on PC (2026-12-05):** Exhibition run `out/pc_runs/jfix_off` (copies off): jersey numbers and name bars draw
complete in close-ups and on the field; `exh3` (before) shows half digits. Not yet seen on deko3d or the console.

### Grainy videos: a wrong rewrite in two machine copies (found and fixed 2026-12-05)

The user: intro and demo videos grainy with horizontal lines, in-game videos fine. Captures: clean before the copies
and under `banjo_cpu_verify` (the original's result used), small dashed marks in blocks with the copies. Detector:
`out/bisect/dash_detect.py`.

- Isolated on PC without a rebuild (the PC build is hooked): direct dispatch (`banjo_hot_guard_calls=0
  --banjo_hot_guard_period=0`), 45 s of intro: all copies on, up to 1,919 marks a frame; only
  `banjo_cpu_native_sub_83231880=false`, 0 in every frame. The guard also reported that copy once (`v9` differs, after
  27 calls) and switched it off; a run in which it is not caught early keeps the broken output, and the Switch builds
  (copies in place) have no guard.
- Cause: `tools/ssasr_copy_rewrites.py` / `ssasr_native_gen.py`, the "raw" rewrite (a vector loaded and stored again
  unchanged is copied as bytes). `writes_vector` knew only the `.u8/.u32/.f32/.u16` store forms, so a `vpkswss` /
  `vctsxs` (`.s16`, `.s32`) between the load and the store went unseen and the store wrote the old bytes.
- Fix: every mention of the register that is not a plain vector load now ends the rewrite. A scan of the generated
  copies (`out/bisect/fix_stale_raw.py`) found 6 stale stores of 2,098: 2 in `sub_83231880` (the video) and 4 in
  `sub_8246B6C8` (119 console samples; `vctsxs` results stored as the floats they came from; what that damaged on
  screen is not known). The generated headers were patched in place; the next full post-codegen writes them with the
  fixed tool. The tool comes from the base: handoff patch (step 11).
- The other differences the guard logs in these runs (`830D2850`, `830D3BC0`, `83AD8C30`, `83B16340`, `83BE01D8`) are
  one stored byte `0x7f` / `0xff`, the sign of a NaN as it appears, with no raw store in them; left on.

**Instrumented PGO+LTO build, with both fixes (commit da49b81b):** done (exit 0), NRO sha256 `a1895a99d5567fb5...`,
224,925,024 bytes, ELF in `out\console_symbols\a1895a99\`, staged in `out\console_test_pgo\switch\nxcaa2014\` (NRO and
`renut.toml` only). The rebuilt shader package is built into it (found byte for byte in the NRO). The DKSH cache and
pipeline list on the card stay: the cache's keys are hashes of the GLSL text, so the changed shaders are compiled anew
and no stale entry is used. The older cache files were moved out of the staged folder (`out\console_test_pgo_old\`) so a
copy does not replace the card's. The earlier training NRO (`9a6b5860`) has both bugs: not to be trained with.

**Installer:** its translator (`wasm/renut_hlsl`) was rebuilt from this port's sources (Emscripten 6.0.11 in
`E:\xbox360\NCAA14\tools\emsdk`), now with `-ffile-prefix-map` so the module carries no folder of this PC.
`test/chain_sample_node.mjs` over all 601 containers: 601 made, 0 failed; 61 equal the native GLSL byte for byte, 540
differ (expected: the page's DXC is a newer version than the native build's). The three pixel shaders that gained
`textureGrad` have it in the installer's output too. `test/full_node.mjs` (the whole package) has not been run: it
needs `release/manifest.json`, which `tools/make_release.py` writes once the release NRO and pipeline list exist. The
tests need the newer Node that came with Emscripten (24.19), not the PC's Node 20.

### Helmets, first look (2026-12-05)

- PC capture `out/pc_runs/rdc_face3/capture_02_frame10091.rdc` (Florida close-up): the helmet shells draw correctly,
  with their decals. The shell is `vs_6ca6f6bd33c044be` / `ps_008de787cf1d391a` (events 2208, 2395), textured from the
  team's BC textures and the 256x4096 digit atlas.
- That shader is not one of the six with `getGradients`, so the jersey fix is not expected to change the helmet shell.
  The same PC frame also shows no numbers on the white jerseys.
- `ps_e35c9f5145433740` (in `crowd_exh/capture_01`) shares the numbered-uniform path; its draws there are small,
  distant players.
- PC Exhibition after both fixes (`out/pc_runs/direct_exh`, every copy on, Auburn against Alabama): both teams' helmets
  draw in their colours, with numbers or stripes. The user's two cases (Notre Dame's dull gold, Oregon State) have not
  come up in a PC run: to be checked again on the console with the new build.
- The console report ("single colours, decals sometimes missing") is not reproduced yet. Needed: which team and
  uniform looked wrong, to capture the same one on PC; if PC draws it right, the fault is on the deko3d side (compare
  the open intermittent pale shells in the emulator, above).

## Quit-to-menu crash (console, 2026-12-05)

- Report: three crashes when quitting a running drill/game back to the main menu (training run `a1895a99`, then the
  non-LTO `da089364`, three diagnostic builds, and the older `f9628ede` from before the raw-store fixes: all crash).
  Deterministic: same fault address, same stack data. Not LTO/PGO, not the restored raw stores, not memory (flat at
  624 MB committed, no failed commits), not a thread-stack guard page.
- Cause as far as found: guest `sub_824B9228` (the title's statically linked RtlFreeHeap, heap `0x40000618`) is called
  with block `0x79AA35D0` on a long-lived worker thread. It reads the header flag byte at block-16+5 = `0x79AA35C5`,
  which lies in the 0x70000000-0x7EFFFFFF range this port keeps for thread stacks and is never mapped. The heap-call
  history (1403 calls) has nothing near it; a scan of all guest memory finds no place holding the pointer, so it is
  computed in a register. The generated code keeps no link register, so the guest caller is not recoverable from a
  backtrace. Likely a stale or wild pointer that the console's address space happens to tolerate.
- Diagnostics added (no behaviour change): a heap-call history, the pointer scan and a protect map printed in the
  access-violation report (`sdk/src/system/xmemory.cpp`).
- Fix (guard, to be confirmed on the console): `app/src/cpu/nxcaa_heap_free_guard.cpp` hooks `sub_824B9228` and, when
  the block header is not committed host memory (so it cannot be a block the game allocated), skips the free and
  returns TRUE. Real blocks are always mapped, so every other free runs the game's code unchanged.
  Switch `nxcaa_heap_free_guard = false` to A/B. The first 16 skips are logged.
- PC: could not reproduce. The scripted run reaches an exhibition or a Nike drill depending on timing (the start of the
  game varies by minutes), and the pause menu was not reached; a 100 s boot with the guard shows no skips and no crash.

### Quit-to-menu crash: confirmed fixed (console, 2026-12-06)
The first guard build (4d218ddf) did not fire: tools/direct_calls.py had turned 13 generated calls of sub_824B9228 into
direct __imp__ calls, which skip a hook (tools/hook_bypass_check.py reported it). After `direct_calls.py --redo` the
guard is reached. Console log (NRO d6a74961, quitting a game and a drill): "[nxcaa_heap_free_guard] free of unmapped
block 79AA35D0 (heap 40000000, flags 0) skipped" twice (the same block both times), no crash, play continued.
Lesson: after adding a hook, run tools/hook_bypass_check.py (post_codegen in full) before building.

## GPU cost analysis (2026-12-06, logs 1504 / 1518 / 1528)

Console baseline (1504, own cache of 961 variants): gameplay about 33 fps, GPU mean 26.4 ms a frame (19-36), render
thread 9-17 ms, 2-4 compiles. Top costs: resolves 4.45 ms (about 18 colour resolves a frame), pixel shader 861FBA37CA9C1A4D
(2.84 ms, the edge-detect / blur post pass, five conversion-branched taps), C4DF27BD64DA14A4 1.7 ms, EF462022CBC45650 1.3 ms.

Predicted shader cache: the first try (1518) loaded only the user's old 450 variants: our NRO reads cache version 1
only, and the predictor's output was version 2 (zstd, from --dksh-dict). The reader would also have cut such a file down
to its header (LoadCache truncates after the last whole record). Converted to version 1 (7,015 variants, 27 MB). Rerun
(1528): 7,019 variants read in 438 ms, 4 compiles at boot, none in play; gameplay unchanged (33-40 fps, GPU 19-36 ms).
Compiles were never the gameplay limit. Lesson: do not pass --dksh-dict for this NRO.

RenderDoc, PC capture out/pc_runs/crowd_exh/capture_01_frame10444.rdc (Dec 4 build, exhibition gameplay, 2,050 draws):
 - pass 4: 1,538 draws into the 1280x720 RGBA16F scene; pass 17: 353 UI draws into the 1280x720 RGBA8 target.
 - Between them a post chain: depth copy to R32F, tone/convert to R10A2, 640x360 bloom/shadow passes, 160x90, then a
   blur ladder 640x360 -> 320x180 -> 80x45 and back, five full-frame resolves (events 8565, 8664, 8675, 8784, 8890 and
   10205 to the present pass).
 - Every full-frame resolve copy is read by a later draw that also writes the same target (8672, 8735, 8887, 8899): the
   copies exist because a draw cannot sample the image it writes. None is unread, so none can be skipped. The saving
   would be a ping-pong target (draw into the copy's image instead of copying), which removes a full-frame copy
   (about 0.25 ms each on the console) but changes which image later draws expect: a larger renderer change, not tried.
 - Draw 8899 (a full-screen 3-vertex draw reading the copy of the target it writes) is NOT an identity: it differs from
   its input by up to 123 levels in 12 % of pixels (mean 1.2), so it is a real filter and cannot be dropped.
 - The capture has no GPU labels (shader hashes), so 861FBA37 cannot be located in it. This capture is also older than
   the current build. A fresh gameplay capture with the current build (PC, RenderDoc) is the next step before changing
   the post shaders or the resolves.

### GPU static analysis: what is expensive (2026-12-06, from logs 1528 block at 22.7 ms a frame)

Static look at the compiled variants (out/deko3d_shaders/glsl_opt, dksh) against the measured pass times. Cost per
shaded pixel (ms / M pixels shaded, the log's own numbers):

- resolves 0.78 ms per 0.92 M px = 0.85 ns/px: the bandwidth floor of a full-frame copy (about 5.5 per frame, 3.96 ms)
- 2011AB2B blended full-screen 0.7 ns/px (a plain blend; the floor for any full-screen draw)
- D010BFD1 1.5 ns/px (45.6 draws), 4C021E9D 1.8, C4DF27BD 1.8
- EF462022 3.1 ns/px (dksh 26 KB), 861FBA37 3.6 ns/px (dksh 15 KB, 3.29 ms for one draw)

861FBA37 is an FXAA-style edge pass: the centre tap plus four half-pixel diagonal taps of texture 0, then a second
group of four fetches (textures 1 and 2) down the other branch. The five sample conversions are guarded by uniform
branches (g_sasrtConv0..2, g_sasrtPlainFetch); the texture size is recomputed per tap from a uniform or textureSize.
It costs about 4x a plain full-screen draw, so it is ALU/register bound rather than fetch bound (only 9 fetches). The
dead conversion code (about 40 lines per tap) is the likely cause (live registers, 15 KB of code); baking the
constants into the variant is worth trying but the ceiling is unmeasured: if it reached 1.5 ns/px it saves about 1.9 ms.

Third group not seen before: about 1,000 draws a frame that shade almost no pixels (D81E24BE 313 draws, 3ED0D30D, 3F6783C2,
07C57339, DDF779F7, CA49C1DB, E4BBE935, 31F55F16 ...) cost about 4.2 ms together. Per-draw front-end/vertex cost
rather than pixel cost; not yet examined (likely depth-only or occluded draws).

Targets by size: resolves 3.96 (ping-pong target removal, ceiling about 3.4), 861FBA37 3.29, the tiny-pixel draws 4.2,
C4DF/4C02/EF46 3.6 together. Needed from the console to confirm ceilings: the clock sweep and ceiling toggles run.

### GPU ceiling diagnostics (drafted 2026-12-06, NOT built or run)

In-run A/B targets 400-415 (banjo_renut_ab_target / banjo_renut_ab_targets) that turn work OFF in the off half, so the two
halves' GPU ms a frame ("[renut A/B]" lines, summed by tools/ab_halves.py) give the most each piece could save. They change
the picture in the off half; diagnostics only, never on in play.

- 400-411: draws of the pixel shader at that place in `banjo_renut_diag_skip_ps` are not drawn (default list: 861FBA37,
  C4DF27BD, 4C021E9D, EF462022, D010BFD1, then the near-zero-pixel group D81E24BE, 3ED0D30D, 3F6783C2, 07C57339,
  DDF779F7, CA49C1DB, 573DB6DC). 412: the sixth on together. 413: the first five together (post chain).
- 414: the colour resolve is not done at all (render/draw.cpp, in the resolve chain before DrawResolveCopy). 415: ResolveDepth
  returns at once.
- The skip is at the top of DrawStateLocked (before the fast path; the sasrt inert-draw skip sits there too), so fast-path
  draws are caught. Sources changed: banjo_renut_tuning.cpp/.h (cvar, accessor, AbName), render/draw.cpp. Not compiled yet.
- Run config: out/console_test_diag/switch/nxcaa2014/renut.toml (ab_s 6, nine targets, a lap of 108 s; at least four laps
  in live play). Needs an NRO built from these sources. GPU clock sweep: a second run of the same config with the GPU
  clock raised by the user's own tool; a pass that does not speed up is bandwidth bound.

### GPU test menu row (2026-12-06, the user: "build the options into a menu ... so i can toggle without editing config")
- The base's game menu (game_menu.cpp) already opens by a button combo (input_menu_combo; + closes it). A bare - is the
  game's own Back button, so the diag config sets L+R+MINUS. Opening blocks the game's input until the buttons are up.
- renut_app.h: NxcaaGpuTestRows (set with blur::SetGameMenuRows) adds a first Settings row "GPU test" with 17 choices
  (Off, 414, 415, 413, 400-404, 412, 405-411). It sets the new cvar banjo_renut_diag_hold live (SetFlagByName).
- banjo_renut_tuning.cpp: the render thread's per-frame tick holds that target OFF through AbApply (and back to on when
  the row returns to Off), logging "[diag] hold: target A -> B". Ignored while banjo_renut_ab_target(s) is set.
- Not written to the player's file: every choice's toml value is 0 (the menu removes the key at the default).
- Reading a run: the "GPU profile: X ms per frame" lines (10 s) between two "[diag] hold" marks. Settle 10 s after a
  change before reading. NOT compiled or run yet.

### Console diagnostic run 1928 (2026-12-06): what it showed
- The game menu (L+R+MINUS) and the GPU test row work on the console: every hold (414, 415, 413, 400-404, 412, 405-411, Off)
  logged "[diag] hold". Per-shader timing mode runs at about 4 fps, so only the per-shader ms table is usable, not fps.
- Skip-toggle totals are unusable: a gameplay window swings between about 17 and 37 ms with the scene, and each hold got
  1-6 windows. Use the per-shader table, or the in-run alternating A/B over many laps.
- Typical window (24-25 ms): resolves 3.8-3.9 ms (5.1 M px, 0.75 ns/px, the copy floor), 861FBA37 3.0-3.2 ms (one 0.92 M px
  draw, 3.3 ns/px), C4DF27BD 1.63-1.69, D010BFD1 1.6-2.4 (50-70 draws), 4C021E9D 0.9-1.2, 573DB6DC 0.8-1.1 (107 draws),
  EF462022 0.65-0.72, 4C545E2A (160x90) 0.5-0.65, FEC3EF5B (320x180) 0.48, depth resolves 0.49, present 0.48.
- Correction to the static analysis above: 861FBA37 is NOT carrying dead conversion code in play. The base's plain-fetch
  specialisation (sasrt_gpu_plain_fetches, 396 pipelines in 10 s) folds the sign/gamma/exponent blocks for plain fetches
  as spec constants of the draw; the glsl_opt file is the generic variant. What is left is 9 bilinear fetches and the
  filter ALU: 3.3 ns/px is about the texture rate of a handheld-clock Maxwell (about 8 bilinear texels a clock at 460 MHz),
  so it is likely texture-bound, not ALU-bound. Unconfirmed: needs the clock sweep (core vs memory clock).
- Consequence: no single pixel-identical shader fix is worth several ms. The GPU frame is about 15 full-screen passes at
  0.5-3 ms plus 5.5 full-frame resolve copies (3.8 ms). The largest pixel-identical item left is removing resolve copies
  (surface image swap / ping-pong when the next draw overwrites the whole target and does not blend), which needs the
  renderer's surface-to-texture aliasing understood first and has regression risk (a full-target overwrite must be proven).


### Resolve copies: the base already has the shortcut, it is off (2026-12-06)
The 1928 log's colour hand-over line (banjo_deko3d_color_handover, on) shows in play, per 10 s: about 5,200-5,900 resolves not drawn, but 3,000-4,100 drawn after all, 2,600-3,600 of those because a draw writes the target while the resolve is still in its image. Our post chain draws over the resolved target, so the hand-over gives up and copies. The base carries the fix, dmc_renut_handover_fullscreen_take (draw.cpp, off by default): an opaque, unblended, untested full-viewport rectangle over a handed target takes the image instead of copying it first. It is not exact in principle (the rectangle's own corners are not checked), so it stays a separate config and the user's decision. The key is compiled into both staged NROs (checked in the binaries). Staged: out/console_test_take/switch/nxcaa2014/renut.toml (release NRO, the key on, GPU profile on). Expected gain: up to the colour resolves of the post chain (the resolves line was 3.8 ms of the timed frame). Unverified until the console run.

### What else the logs say: prioritised list (2026-12-06, logs 1311, 1528, 1928)
Gameplay is GPU-bound: frame 24-27 ms, GPU 20-23 ms, render thread 10-12 ms (1,432 draws a frame, 97.5 % on the fast path). Swap interval 1, three images; menus hold 60 fps (GPU 7.5 ms).
1. Full-screen take (dmc_renut_handover_fullscreen_take): 2,600-3,600 colour resolves a 10 s are drawn only because a draw writes the target. Staged, the user tests. Then make it exact (corner check or a shader list).
2. Clock sweep: says whether the 15 full-screen passes (861FBA37 3.0 ms and others) are core- or memory-bound.
3. The long tail: the 24 listed shaders add up to about 21 of 28 ms in the timing mode; about 7 ms is hundreds of small draws not listed. Raise the profile's list length (needs a rebuild), then look at the scene draws (stadium, players, crowd).
4. Depth resolves (0.43-0.5 ms): 200-386 a 10 s drawn after all because a draw writes depth or stencil. Small.
5. Frame-time spikes (1 % low 9-15 fps, longest 80-140 ms): GPU-bound scene changes, plus a few frames with GPU and render both normal (the game thread). Slow SD reads on one streaming thread: 283 reads over 16 min, median 12 ms, 16 over 30 ms (qkl_stream.AST, qkl_cache.AST). Check whether the game waits on them before acting.
6. CPU (machine copies, mixer native, CG-13): the render thread and guest CPU are not the limit until the GPU is under about 16 ms. Later.
7. Latency: input to present 44-79 ms, a queue behind the GPU-bound frames; falls with the frame time.
8. Hygiene: "exponent adjust" warning (804 binds a 10 s, all negative; values may be 2^adjust too small, check where); 24 harmless failed opens of cache:\Replays; merge the 1856 shader cache into the predicted v1 cache before release.

### Bundled build: checked full-screen take, longer GPU profile (2026-12-09)

- PC capture crowd_exh frame 10444 (tools/rdc_take.py): every draw that follows a copy of its target with a full-size
  viewport covers the whole target. The passes with smaller viewports (20x11, 1x1) are rejected by the viewport test.
- nxcaa_fullscreen_take (0 off, 1 checked, 2 unchecked; game menu row 2, live). 1 skips the copy only when the vertex
  shader passes its position through (tools/passthrough_vs.py: 15 of 222, header render/nxcaa_passthrough_vs.h,
  regenerate when the shaders are translated again), culling and user clip plane are off, and the vertices form an
  axis-aligned rectangle over every pixel centre. Anything unknown keeps the copy. A "[take]" line every 10 s says how
  many were taken and why the others were kept; a VS outside the list is logged once with its hash.
- GPU profile list: 60 lines (220 with banjo_renut_diag_gpu_shaders), then the sum of the rest.
- Exponent adjust: not a picture error. The shader applies it (sasrt_renut_texture_exp_adjust, on); the warning text was
  out of date and is now an info line that says so.
- Depth resolves "drawn after all": not done. The draws that force them are tests-and-writes of depth during the scene,
  which do not overwrite the whole target, so this take cannot apply. At most about 0.4 ms.
- Shader cache: the console's 1856 cache already holds every predicted variant plus 41 more (7,056 total, version 1).

## Correction: not only GPU-bound (2026-12-09)

See HANDOFF-60FPS.md section 2.2. The statement "gameplay is GPU-bound" above holds only for the heavier windows.

## Status 2026-12-18

Where it stands: boots and plays, audio fine, about 42 fps mean in regular play (handheld, 1280x720), no crash in the last two
console runs (27 and 16 minutes) after two earlier crashes during A/B sweeps.

Tested on the console and kept:
- PGO + LTO build with the shader files beside the NRO (the big step, about 27 to 36-40 fps).
- Audio: XMA kicker on core 3 at priority 45.
- Null guest call guard (`ncaa_null_call_guard`): logs `[null call]` and returns 0 instead of aborting. No `[null call]` line has appeared since.
- `banjo_system_core = 2` (game threads may use core 3): +1 fps, core 3 17 % idle (was 24), audio fine.

Tested and not kept or not proven:
- In-run A/B sweeps of 11 switches, then 4 again: the second sweep did not repeat the first, so A/B 95 and 530 stay on and none of the others changed. (The sweep's off minus on GPU gap was about +2 ms for every switch, a sign the method has a bias.)
- `sasrt_gpu_tiled_cache`: no consistent gain.

Open crash: a bad-pointer read (guest 0x09000004) in a game worker thread, looks like a race in the game's own code; the guard does not cover it.

Where the time goes (GPU 18.8 ms): one 1280x720 colour+depth pass is 13 ms, shading about 6 times the screen; resolves 2.7 ms; four full-screen post shaders about 4 ms. CPU: 280-380 % of 400 %, the guest code is flat and the renderer's hot code is already tuned by earlier ports. The 2026-12-09 review's conclusion still holds: 60 fps does not add up with the pixels identical.

Decisions open: the 11:11:10 scene format (toml test, small picture change), FXAA off (picture change, needs a build), and anything that lowers resolution (rejected).

## Status 2026-12-20

Where it stands: plays on the console at about 42-44 fps mean in handheld gameplay (1280x720, stock clocks). The goal is
55-60. The current line of work is the worktree `E:\xbox360\NCAA14\ncaa-base987`, branch `base-sync-987` (never
pushed; `ultimate` is untouched since 12-18). The last committed state there is c96a20e1. The work listed under
"Uncommitted" below is not committed yet.

### What limits the frame (12-19 and 12-20 console data)

Both CPU and GPU are over the 16.7 ms a 60 fps frame allows:

| Stage | Gameplay ms a frame | Gap to 16.7 |
|---|---|---|
| Game thread 1 (submits every draw, core 2) | about 19 (81 % of a core) | 3-4 ms |
| GPU | about 20.4 (17.5 in the 12-20 run) | about 4 ms (less on 12-20) |
| Game thread 2 (simulation) | about 14.6 | fits |
| Renut render thread | about 10-13 | fits |

All four cores are about 88 % busy and core 3 (audio) is 97 %. GPU-only cuts barely move fps: skipping C4DF27BD took
2.7 ms off the GPU but gave about +1.3 fps. Cuts that lower CPU and GPU together pay best. The crowd is the clearest
example.

### Tried since 12-18, with results

| What | Result | Kept? |
|---|---|---|
| `rr6_frames_ahead = 2` + `ssasr_handover_pingpong` (7_overlap) | 43.0 fps against 40.3-42.1, but froze (20 null calls) | frames-ahead 2 dropped. Pingpong untested alone |
| Draw census (8_census): do the 13 busiest per-draw functions see repeat inputs? | only 8246B6C8 repeats (71 %), camera 21 %, the rest about 0. Memoising would save at most about 0.5 ms | dropped as a direction |
| Same build: white 3D scene | a census probe gave Renut-hooked 82468FA0 its own copy, so the hook never ran. Rule: never give a copy to a hooked function | fixed |
| "Skip D3D packet writes" (the 0x8244-0x8248 range) | the range is mostly the game's own render code, not D3D. At most 1-1.5 ms | withdrawn |
| `ssasr_submit_worker = true`, core 3 (10_submit_worker) | 42.1 fps, inside the baseline range. Exact, but no gain | not kept |
| Resolve census and split (11, 12) | resolves 3.05 ms a frame. Only the scene's 10-bit resolve could go exactly | led to the next row |
| `nxcaa_fused_fp10_exact` (resolve straight into the 10-bit target) | turning it off costs about 2.9 ms GPU (16_stack_ab, 4 of 5 matched pairs) | kept, on |
| Port SMAA / upscaling / dynamic resolution / cap (15_menu_settings) | SMAA never runs in NCAA (0 frames). Upscaling does nothing at 720. Dynamic resolution gave no gain | nothing to win |
| Crowd + seats off, in-run A/B (14_crowd_ab, after hooking Swap, not Present) | 40.2 → 43.3 fps, GPU -2.4 ms, render thread -1.3 ms, about 90 fewer draws | measurement only. A cheaper crowd is the user's call (crowd is negotiable) |
| Stack A/B (16_stack_ab, matched draw counts only) | C4DF27BD 2.7 ms, D010BFD1 about 1.5, FXAA-like 861FBA37 0.8, EF462022 about 0, all colour resolves about 0 | PGR3 post hand-over dropped (resolves cost about 0) |
| Faster exact C4DF27BD / D010BFD1 | none possible: C4DF27BD is 6 fetches + 3D LUT, already branch-stripped; D010BFD1 is overdraw of large alpha-cut quads | no change |
| Mid-frame kick `ncaa_midframe_kick_draws` (17_midkick, run 026) | no effect: list splitting (`banjo_deko3d_kick_submit`) is off by default on the Switch, so 0 lists split | toml fixed (kick_submit on, 200 draws). See the 12-20 run |
| Stack sampler as the freeze cause | disproven: run 026 froze with the sampler off | — |
| Base sync to ultimate base port 987 (4618885d) | merged on `base-sync-987`, 29 conflicts resolved. NCAA's jersey-gradient shader text kept | done |
| Merge leftovers | white PC picture (tfetch2DGrad defined twice) and a double "Grad" in the translator. Base's RegGradientsOn() now off unless `RENUT_RECOMP_REG_GRADIENTS=1`. NCAA's three A/B numbers moved 731/732/733 → 901/902/903 | fixed |
| Memory predictor recorder (PC, `--banjo_cpu_enhancements=false`) | built after two fixes (the .exe was 2.85 GB; WASAPI → DirectSound). Three tries never reached gameplay: a title stall, a deadlock at match intro, and a write to read-only code | paused. Retry from the new base |
| Threading census from the recorder runs | 4,758 handle lookups and 114 critical-section waits a second. PulseEvent never used, so `thread_event_pulse_exact` is not the freeze | keys staged in 18_base987 |
| Hand natives (7 game + memcpy 82FF6A00 + state flush 8246AC80) and the copy lines for 82467FD8 / 82469110 | PC guard: 150k-6.5M calls each, 0 differences after two fixes. Side-by-side: 57,500 animation cases, 0 differences | in the 12-20 release |
| PGO retrained on the worktree (12-20) | profile merged (869 .gcda). The old main-trained copy is in out/pgo-inplace-main-copy | done |
| 12-20 release (natives + new PGO) on the console, renut_028 | 44.1 fps mean, median 44.2, worst window 30.8, GPU 17.5 ms (34 windows; 12-19 runs: 41-47 mean). About +1-2 fps, within noise. Froze at 22:18 (null calls, see below) | on the card |

Caveat on the 12-20 run: the card still had the 17_midkick toml, not 18_base987. So mid-frame kicks every 200 draws
and list splitting were on (1,100-1,270 lists split per 10 s). The base's in-run A/B 733 (backlog cap from the round
line) was also flipping. The 18_base987 keys (inert-draw check off, tags check 256, perf call counter off, the two
threading keys) have not run yet. The base also logs "No config file ...: defaults" right after "Loaded config" even
when the toml loaded: an `else` attached to the wrong `if` in sdk/src/ui/rex_app.cpp. Trust "Loaded config".

### The freezes: two kinds

1. **Null-call freeze** (12-18 renut_017, 12-19 7_overlap, 12-20 renut_028): about 20 `[null call #N]` lines from 2-3
   job workers in under a second, then the 10 s frame lines stop. The stall dumps (banjo_profiler.log, named with
   renut.map) show the main game thread spin-yielding in the job wait `sub_82488530`, the workers on semaphores, and
   the renderer idle. Working theory: a job with a null callback is skipped by `ncaa_null_call_guard`, never completes,
   and main waits forever. Not caused by the natives: the 12-18 build had none. Not the replay-file open failures:
   they happen 17-26 times in every run. `sub_82A25048` (blamed on 12-18) null-checks both of its indirect calls.
2. **Redraw freeze** (11_resolve_census, run 026): the renderer redraws one frame at 60 fps, the simulation thread
   drops to about 3 % in short sleeps, and input is dead. The stall watchdog does not fire. No null calls.

Diagnostic for kind 1 (uncommitted; release NRO built 12-20 23:09, app/out/switch-pgo-use/nxcaa2014.nro, not on the card yet): on the first 3 null
calls, log the host return address and the guest call chain from r1 (`RexCurrentGuestChain` in xthread.cpp). The
first one also triggers the full stall dump with every guest thread's chain (`RexRequestStallDump`). To name the
caller, subtract the dump's module base from the host return and look the offset up in renut.map
(`tools/map_name.py <renut.map> <file>` names every `+0x` offset in a file). For kind 2: before quitting, put an empty `logs/rex/stall_dump` on the card.

### Uncommitted on base-sync-987

`ncaa_hand_anim.h` (new), `hand.txt`, `localized.txt`, `banjo_hand_natives.h`, `banjo_hot_guest.cpp`,
`banjo_renut_tuning.cpp`, `d3d/hooks/draw.cpp`, `render/draw.cpp`, the XenosRecomp merge fixes (`shader_common.h`,
`shader_recompiler.cpp`), `renut_manifest.toml`, and the freeze diagnostic (`function_dispatcher.cpp`, `xthread.cpp`,
`stall_watch_switch.cpp`). Never commit `pgo-inplace/`, `app/assets` or anything under `out/`.

### Next, in order

1. The freeze: put the diagnostic build on the card and play until it freezes. Name the caller, then fix why the job
   callback is null rather than skipping it.
2. A console run with the 18_base987 toml (the log-decided and threading keys), with kicks set deliberately on or
   off, so the 12-20 numbers have a clean baseline.
3. Commit the uncommitted work on base-sync-987 (no push).
4. Still open from the base audit: predictor and run-ahead rules (needs a recorder that reaches gameplay), natives
   for 8246B6C8 and 8246D838, the 82A846A8 copy's one-vector-register difference, and the trials
   (`audio_xma_kick_without_lock`, `banjo_renut_core_layout`, the fourth core, BLUR_NEAR_EXACT).
5. Picture decisions for the user: a cheaper crowd (up to about 2.4 ms GPU and 1.3 ms render thread), FXAA off
   (0.8 ms), the base's pwl_exact gamma pass, and frame generation (LSFG). Already rejected: lower resolution. Tested
   and dropped on 12-10: rg11b10 scene format, yield backoff 20.

### The CPU memory predictor: attempted 12-20, failed, rules still do not exist

What it is: the base's predictor (`docs/memory-predictor.md`) prefetches guest data before the game reads it. It never
changes results. It needs per-game rules in `app/src/cpu/hot/prefetch_ahead.txt` (and `silent_stores.txt`). NCAA's
are empty: they were never made, and the base's own list is Katamari's. Other ports gained from it: Katamari main
thread 28 %, PGR4 2-6 %. The CPU is NCAA's first limit, so this is a real gap. The run-ahead helper (port 908) needs
per-game rules the same way, and also has none.

How the rules are made: a PC recorder build simulates the A57 caches for every guest memory access, records about
10 s of busy gameplay three times, and then a search (`prefetch_tune.py` / `trail_tune.py`) writes the rules. The
rules are keyed by guest address, so they carry over to any later codegen or base sync. The PC is the only place it can
run: Horizon does not expose the CPU's cache-miss counters to homebrew, and the model would be far too slow on the
Switch.

What was done (main tree `NCAA 2014-nx-ult`, old base at port 790):
- Recorder build `app/out/pc_census` (`out/miss/build_census_pc.bat`, launcher `out/miss/run_recorder.ps1`,
  `out/miss/hotkeys.ps1`). The exact generated code it was built from is saved in `out/miss/RAW` and `out/miss/GEN`;
  the search must use those.
- Gate added to `app/src/cpu/miss_census.cpp`: the model stays off until `logs/miss_on` exists, and a recording
  starts on `logs/miss_trace.go`. Hotkeys: Ctrl+Alt+1 turns the model on, Ctrl+Alt+2 records.
- Fix 1: the .exe was 2.85 GB, over the Windows loader limit (2.3 M access sites x 1 KB of static tables). Each site's
  32 miss lines are now allocated on first miss: 878 MB. Committed on base-sync-987 as c96a20e1.
- Fix 2: WASAPI stopped opening the speakers after a headset reconnect, and the game quit at once (black window
  flash). The launcher uses DirectSound now.

Why it failed: the recorder must run with `--banjo_cpu_enhancements=false` (no machine copies), a mode NCAA had never
been run in. Three tries, three different failures, none reaching gameplay:
1. a 7-minute stall on the title screen (it got past this once on a relaunch);
2. a freeze at the match intro, with two threads waiting on each other;
3. a crash writing to the game's own read-only code while loading the match.
Even when working it ran at 2-6 fps, so reaching a match took 10+ minutes. It was paused on 12-20.

What it did give: the runtime threading census (4,758 handle lookups and 114 critical-section waits a second, no
PulseEvent), which set two keys in `out/console_tests/18_base987/renut.toml`.

To try again: build the recorder from base-sync-987 (the newer base has stability fixes and a cheaper predictor
helper, ports 791-839). Then check yourself that it reaches a match before asking the user to play it. The worktree's
normal PC build also stops on the first LOADING screen (game alive, no file reads), which needs fixing first. The
recorder's file format did not change between ports 790 and 987, but recordings must be searched against the code
the recorder was built from. Natives added later (for example 82FF6A00) switch off any rules inside those functions.
