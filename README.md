# nxcaa2014

NCAA Football 14 (Xbox 360) running natively on the Nintendo Switch. A static recompilation of the game's code
(ReXGlue) with a deko3d renderer, built as a homebrew `.nro`. Work in progress: it boots and plays, it does not hold
60 fps yet.

**You need your own copy of NCAA Football 14.** No game files are included or distributed here.

## Status

| | |
|---|---|
| Boots, menus, games, stadiums, weather | works |
| Audio, announcer | works |
| Full stadium games, Test C | Build 14 averaged 38.56 FPS and 93.02% simulation speed. Build 10 averaged 39.22 FPS and 91.70%. |
| Latest Switch test | [Build 15](docs/NCAA-build15.md) averaged 36.92 FPS and 89.71% simulation speed. Build 14 remains the baseline. |
| Performance target | Full simulation speed at 50+ FPS, then 60 FPS |
| Resolution | 1280x720 internal |
| Shader compile stutter | none with the shader cache from the installer (`deko3d_shaders.bin`) |
| Known gaps | the frame rate; short hitches when a new area loads; a rare crash back to the home screen (two seen in about 6 hours of play, both a game worker thread; the null-call case is now skipped and logged) |

## What you need

- A Switch running custom firmware (Atmosphere) that can launch `.nro` homebrew from the Homebrew Menu.
- An SD card with a few GB free (the game files take most of it).
- Your own NCAA Football 14 disc image (`.iso`) or its extracted files.
- A desktop Chrome or Edge browser, for the web installer.

## Install (recommended: the web installer)

1. Open the **[web installer](https://digdat0.github.io/nxcaa2014-installer/)** ([source](https://github.com/digdat0/nxcaa2014-installer)).
2. Pick your `.iso` (or extracted folder). Everything runs in your browser; your files are not uploaded.
3. Download the zip it makes and unzip it onto the SD card root, so you get `/switch/nxcaa2014/`.
4. Launch **nxcaa2014** from the Homebrew Menu (hold R while starting a game, or use the album applet).

The installer builds the shader files from your game, so the NRO itself carries none of them.

## Install (by hand)

1. Download the files from the [latest release](../../releases) and unzip `nxcaa2014.zip`.
2. Copy these to `/switch/nxcaa2014/` on the SD card:
   - `nxcaa2014.nro`
   - `deko3d_glsl.bin` (the shaders, converted from the game)
   - `deko3d_shaders.bin` (precompiled shader cache; optional, but without it the game stutters while it compiles)
   - `renut.toml` (settings)
3. Put your own game files in `/switch/nxcaa2014/game_root/` (the contents of the disc: `default.xex`, `data/`, ...).

`deko3d_glsl.bin` must sit beside the NRO. The release build does not contain the game's shaders.

## Controls and menu

- The Switch pad maps to an Xbox 360 pad (`input_xbox_layout`).
- **L + R + MINUS** opens the in-game menu (settings, GPU test row).

## Settings (`renut.toml`)

The file is read at start. Edit it on the SD card; a missing key uses its default.

| Key | Meaning |
|---|---|
| `input_menu_combo` | buttons that open the menu (default `L+R+MINUS`) |
| `input_xbox_layout` | Xbox-style button layout |
| `input_rumble` | rumble on or off |
| `audio_xma_kicker_system_core`, `audio_xma_kicker_priority` | audio decoder placement; keep at `true` / `45` or the audio chops |
| `ncaa_swap_thread_off_render_core` | keeps the game's swap thread off the render core |
| `log_level`, `log_file_writer` | logging; turn the file writer on when reporting a problem |
| `renut_gpu_profile`, `renut_gpu_profile_counters` | GPU timing lines in the log (every N seconds); for performance reports |

Other keys and what they do: [docs/off-by-default.md](docs/off-by-default.md).

## Reporting a problem

Turn on `log_file_writer = true` and, for performance, `renut_gpu_profile = 10.0` and
`renut_gpu_profile_counters = true`, play for a few minutes, and attach the log files with a short description (what you
were doing, handheld or docked, build date). Open an issue on this repo.

## What's in this repo

- `ultimate` branch (default): the source: `app/` (the game port and renderer), `sdk/` (the recompilation runtime),
  `tools/` (build, shader and profiling tools), `docs/`.
- [Releases](../../releases): test builds (NRO, shader files, settings).
- Installer: [its own repo](https://github.com/digdat0/nxcaa2014-installer).

## Build from source

See [docs/building.md](docs/building.md) (devkitPro / devkitA64, CMake). Performance notes and the optimisation plan:
[Gameplay recovery, console results and optimization plan](docs/NCAA-performance.md).
The [earlier review](docs/REVIEW-60FPS.md) covers the original investigation.

## Credits and license

Built on [renut-nx](https://github.com/ChanseyIsTheBest/renut-nx) and its ultimate base by ChanseyIsTheBest,
[ReXGlue](https://github.com/rexglue/rexglue-sdk), [reNut](https://github.com/masterspike52/reNut) and
[Xenia](https://xenia.jp). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). GPL-3.0, see [LICENSE](LICENSE).

Not affiliated with Electronic Arts, the NCAA, Microsoft or Nintendo.
