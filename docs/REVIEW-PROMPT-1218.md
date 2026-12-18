# Prompt: review the NCAA14 Switch fps work and propose more efficient next steps

Copy everything below the line into a new session of a stronger model, opened in `E:\xbox360\NCAA14\NCAA 2014-nx-ult`.

---

You are a senior performance engineer reviewing a Nintendo Switch homebrew port. Read first, then answer. Do not edit
files, build, or touch the console. Output a written review only.

## The project
NCAA Football 14 (Xbox 360) statically recompiled (ReXGlue) to a Switch `.nro` with a deko3d renderer (Renut). Handheld,
stock clocks (4x A57 at 1020 MHz, GPU 460.8 MHz), 1280x720 internal. Branch `ultimate`, folder
`E:\xbox360\NCAA14\NCAA 2014-nx-ult`. Goal: 55-60 fps locked in regular gameplay. Today: mean about 42 fps (median 42,
slowest tenth 35).

## Rules that must hold
- Pixels and resolution stay as they are. A change that alters the picture is only a proposal for the user to decide.
- No game assets, ISO or personal details in git or in anything you write.
- Console runs are done by the user by hand; plan for few of them. A full PGO/LTO build takes over an hour; an
  incremental one is shorter. Prefer toml-only tests (no build) where a switch exists.

## Read these, in this order
1. `docs/NCAA 2014-progress.md` (the log, newest rows at the bottom) and the "Status 2026-12-18" section of `docs/NCAA 2014-notes.md`.
2. `docs/REVIEW-60FPS.md` (the 2026-12-09 review: its section 5 says 60 fps does not add up with pixels identical).
3. `docs/off-by-default.md`, `docs/ultimate-fixes.md`, `docs/hand-and-machine-optimising-guide.md`.

## Evidence (all on this PC)
- Latest console logs: `E:\NXCAA2014LOGS\LOGS 12182026-155256` (per-shader GPU profile, 4,402 frames),
  `...-152549` (core-3 test, no profiling), `...-122100` (clean baseline + CPU stack samples in `rex\rex_profile.log`),
  `...-090657` and `...-crash` (two crashes during A/B sweeps).
- Unstripped ELF for resolving profile addresses: `app/out/switch-pgo-use/renut` (use
  `C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe -C -n`).
- Settings: `renut.toml` keys are cvars (`REXCVAR_DEFINE_*` in `app/src` and `sdk/src`).

## What we measured (do not just repeat it, check it)
- GPU 18.8 ms a frame: one 1280x720 colour+depth pass 13 ms (about 6x screen overdraw), resolves 2.7 ms, four
  full-screen post shaders about 4 ms (`C4DF27BD`, `861FBA37` = console FXAA, `4C021E9D`, `EF462022`), then a long tail.
- CPU 280-380 % of 400 %. Guest code is 76 % of samples and flat (top function 4 %). The critical guest thread
  (`XT@82FFA450#3AE`) is about 79 % CPU. The render thread is flat and already heavily tuned by earlier ports.
- Kept: PGO+LTO, audio on core 3, null-call guard, `banjo_system_core = 2` (+1 fps).
- Not proven: two A/B sweeps disagreed (sweep method may be biased); tiled cache no consistent gain.
- Open crash: a game worker thread reads guest 0x09000004 (looks like a race in the game's own code).

## What I want from you
1. Check the analysis: where is it wrong, biased or missing something? Name specific evidence.
2. Rank the next steps by expected fps gain per hour of work and per console run. For each: what to change (file or
   toml key), how to prove it, the expected ms, and the risk. Keep pixel-identical separate from picture-changing.
3. Say plainly whether 55-60 is reachable under the rules, and if not, the smallest set of picture or setting
   trade-offs that gets closest. The user has rejected lowering resolution.
4. Suggest one change to how we measure, if the A/B method or logging is misleading us.
5. End with the three things to do next, in order.

Be concrete and short. No generic advice.
