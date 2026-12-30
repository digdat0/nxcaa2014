# nxcaa2014

**NCAA Football 14 (Xbox 360)** running natively on the Nintendo Switch — a static recompilation powered by [ReXGlue](https://github.com/rexglue/rexglue-sdk) and the [reNut](https://github.com/masterspike52/reNut) deko3d renderer, built on `renut_nx_ultimate_base` (Port 2082).

> **You must supply your own copy of NCAA Football 14.** No copyrighted game assets, `.xex` binaries, or game shaders are included or distributed in this repository.

---

## Quick Install (Recommended — Web Installer)

The easiest way to set up **nxcaa2014** is the browser-based installer. Everything runs locally in your browser — your game files are never uploaded.

1. Open the **[nxcaa2014 Web Installer](https://digdat0.github.io/nxcaa2014-installer/)** ([installer source](https://github.com/digdat0/nxcaa2014-installer)) in desktop **Chrome** or **Edge**.
2. Select your NCAA Football 14 `.iso` image or extracted disc folder.
3. Download the generated `.zip` and extract it to the **root of your Switch SD card** (creating `/switch/nxcaa2014/`).
4. **Create a Forwarder (Recommended — Sphaira):** In **Sphaira**, find **nxcaa2014**, press **X** → **Install Forwarder**, set **Address Space** to **39-bit** and enable **4 Cores**, then choose **Create Forwarder** and launch from the Home Screen. *(If launching from the Homebrew Menu instead, use full-RAM title override by holding **R** while launching a game, not Applet mode.)*

The web installer builds `deko3d_glsl.bin` directly from your game files so the release `.nro` carries zero copyrighted shaders.

---

## Manual Install (from GitHub Releases)

If you prefer to copy files yourself:

1. Download the latest archive from **[Releases](../../releases)** and extract it.
2. Place the files on your SD card in this layout:

```text
/switch/nxcaa2014/
├── nxcaa2014.nro         # Homebrew executable
├── renut.toml            # Configuration file
├── deko3d_glsl.bin       # Shaders extracted/converted from your game
├── deko3d_shaders.bin    # Precompiled DKSH shader cache (eliminates compile stutter)
└── game_root/            # Your extracted NCAA Football 14 disc files (default.xex, data/, ...)
```

> `deko3d_glsl.bin` must sit right next to `nxcaa2014.nro`. `deko3d_shaders.bin` is optional, but strongly recommended so gameplay has zero shader-compilation stutter.

---

## Current Status (v1.0.0 — Base 2082 PGO Pass 3C — Dec 30, 2026)

Measured on retail Switch hardware at **stock handheld/vanilla clocks** (`CPU 1020.0 MHz`, `GPU 460.8 MHz`, `MEM 1331.2 MHz`, 4 cores) in full 1280×720 stadium games:

| Area | Status |
|---|---|
| **Full stadium gameplay, menus, weather, replays** | Working, 100% stock visuals (field, logos, jerseys, crowd, sidelines) |
| **College Football Revamped (CFBR V21)** | **Working!** Drop-in `.ast` replacements + native in-place STFS DLC loading (`dlc/`) |
| **Audio & commentary** | Working (XMA on Core 3, priority 45, lock-free kick + paired pump) |
| **Frame rate (vanilla clocks)** | **53.12 FPS average** (peaks **59.57 FPS**; 84% of active stadium play ≥ 50 FPS) |
| **Simulation speed (vanilla clocks)** | **97.31% average** / **97.70% median** (peaks **100.50%**; 85% of active stadium play ≥ 95%, normal 1.0× guest time) |
| **Render / GPU timing** | **8.52 ms** render thread / **15.61–16.58 ms** GPU busy (under 16.67 ms 60 FPS GPU budget) |
| **Shader compile stutter** | None with `deko3d_shaders.bin` precompiled cache |
| **Resolution & options** | 1280×720 internal; in-game menu supports CMAA2, SMAA, TAA, FSR 3.1, and optional LSFG frame generation |

---

## College Football Revamped (CFBR V21) Support

**College Football Revamped (Xbox 360 V21)** works natively on Switch with zero extra patching — our build automatically reads Xbox 360 STFS DLC packages directly from `/switch/nxcaa2014/dlc/` without unpacking them.

> **You must supply your own CFB Revamped files** from the official [CFBR Easy Installer Xbox 360 Guide](https://github.com/cfbrevamped/CFBR-Easy-Installer/blob/master/XBOX/index.md) (all 6 `.ast` archives + `DLC.rar`).

### Option 1: Web Installer (Recommended)
1. Open the **[nxcaa2014 Web Installer](https://digdat0.github.io/nxcaa2014-installer/)** and select your stock NCAA Football 14 disc/ISO.
2. Enable the optional **College Football Revamped** section, select your Revamped `.ast` files and unpacked DLC folder (with **only one** Oregon pack), and let the installer validate each file and pack them straight into the generated `.zip`.
3. Extract the `.zip` to your Switch SD card root.

### Option 2: Manual Setup
1. Start from a working stock `/switch/nxcaa2014/` install (disc version `0.0.0.2` — **do not** install any Title Update or EA Uniform Packs).
2. Replace the **6 `.ast` files** inside `/switch/nxcaa2014/game_root/` with the Revamped versions:
   - `qkl_boot.ast`
   - `qkl_cache.ast`
   - `qkl_fe2ig.ast`
   - `qkl_interface.ast`
   - `qkl_misc.ast`
   - `qkl_stream.ast`
3. Unpack `DLC.rar` and copy all **23 conference DLC packages** plus **exactly ONE Oregon package** (e.g., `CFBR DLC - Oregon #1`) into `/switch/nxcaa2014/dlc/`:

```text
/switch/nxcaa2014/
├── nxcaa2014.nro
├── renut.toml
├── deko3d_glsl.bin
├── deko3d_shaders.bin
├── dlc/                  # 23 CFBR conference packs + 1 Oregon pack (read in place)
└── game_root/            # Stock disc files with the 6 Revamped .ast files replacing stock
```

4. Launch **nxcaa2014** from the Homebrew Menu. On first launch after adding Revamped, if the game stalls on the first loading screen, close via HOME and relaunch once.
5. **Quick check:** In Play Now, check **UTEP** or **Oregon** uniforms/helmets to confirm the CFBR DLC loaded.

---

## Controls & In-Game Menu

- **Controller:** Switch buttons map to the Xbox 360 layout (`input_xbox_layout = true`).
- **In-Game Menu:** Press **`L + R + MINUS`** at any time to open the settings overlay (**Graphics**, **Controls**, **Game**, **System**).
  - Under the **Game** tab, **Stadium crowd** lets you adjust stadium attendance from **`0% (Empty)`** to **`100% (Full)`** in `10%` steps (default `50%` for best vanilla-clock FPS; takes effect on the next stadium load and saves automatically to `renut.toml`).
- **Exiting:** Close cleanly via the Switch **HOME** menu so caches and saves flush cleanly.

---

## Key Settings (`renut.toml`)

`renut.toml` lives in `/switch/nxcaa2014/renut.toml` and is read at startup. Recommended defaults:

| Key | Recommended | What it does |
|---|---|---|
| `banjo_show_fps` | `true` / `false` | Show on-screen FPS counter |
| `ncaa_crowd_percent` | `50` (`0`–`100`) | Stadium crowd attendance percentage in `10%` steps (`0` = empty stands, `50` = default for best vanilla FPS, `100` = full stock stadium; also in `L+R+MINUS` → **Game** tab) |
| `input_menu_combo` | `"L+R+MINUS"` | Button combo to open the in-game menu |
| `input_xbox_layout` | `true` | Match Xbox 360 face-button positions |
| `renut_direct` | `false` | Keeps Swap (Core 0) and Render (Core 1) parallel for 50+ FPS |
| `renut_resolve_level_textures` | `false` | **Required for NCAA 14** — keeps field, jersey, and sideline composite mipmaps aligned |
| `ncaa_renut_composite_readback` | `true` | **Required for NCAA 14** — reads back GPU-composited field/jersey/crowd textures for CPU compression |
| `sasrt_compile_threads_core` | `3` | Keeps background shader compilation off Core 2 (simulation core) |
| `renut_wake_priority` | `57` | Wakes the frame thread ahead of guest workers on busy cores |
| `audio_xma_kicker_system_core` / `audio_xma_kicker_priority` | `true` / `45` | Keeps audio smooth on Core 3 (changing this can cause audio chop) |
| `log_level`, `log_file_writer` | `"info"` / `false` | Enable `log_file_writer = true` when capturing logs for bug reports |

For all advanced renderer/engine switches, see [docs/off-by-default.md](docs/off-by-default.md).

---

## Troubleshooting & Reporting Issues

- **Stuck on first loading screen after updating files:** Close via the HOME button and relaunch once; the game's utility cache clears automatically on the next boot.
- **Black field or misaligned field/jersey textures:** Make sure `ncaa_renut_composite_readback = true` and `renut_resolve_level_textures = false` are set in `/switch/nxcaa2014/renut.toml`.
- **Reporting a bug:** Set `log_file_writer = true` in `renut.toml`, reproduce the issue, and open a **[GitHub Issue](../../issues)** with your log from `/switch/nxcaa2014/logs/`, whether you were handheld or docked, and your build version.

---

## Building from Source

Requires Windows with LLVM `clang` + Visual Studio Build Tools (for PC build & shader tools), [devkitPro](https://devkitpro.org) (`devkitA64`, `libnx`, `deko3d`) for Switch, Python 3.11+, and your own copy of NCAA Football 14.

- Full build instructions: [docs/building.md](docs/building.md)
- Performance history & architecture notes: [docs/NCAA-performance.md](docs/NCAA-performance.md)
- Base port fixes & switches: [docs/ultimate-fixes.md](docs/ultimate-fixes.md)

---

## Credits & License

Built on [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base) by ChanseyIsTheBest, [ReXGlue](https://github.com/rexglue/rexglue-sdk), [reNut](https://github.com/masterspike52/reNut), and [Xenia](https://xenia.jp). Homebrew icon by [Shiios42](https://www.steamgriddb.com/profile/76561198101481508). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for full attributions.

Licensed under **GPL-3.0** — see [LICENSE](LICENSE). Not affiliated with Electronic Arts, the NCAA, Microsoft, or Nintendo.
