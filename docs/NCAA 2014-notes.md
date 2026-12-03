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

## PC toolchain (this machine)

`tools/pc_env.bat` expected VS 18 Build Tools, `C:\Python314` and MSYS2 clang64. Here: VS 2026 Build Tools installed
for this port (winget), LLVM 23.1.5 (`C:\Program Files\LLVM`), Python 3.15.2 with `xxhash` 4.1.0 and `Pillow` 13.0.0
installed for it (Python 3.10, the default, cannot run the base's tools).
