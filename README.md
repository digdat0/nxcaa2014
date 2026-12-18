# nxcaa2014

A work-in-progress Nintendo Switch homebrew port of NCAA Football 14 (Xbox 360). You need your own copy of the game. No game files are included.

## What's here

- `ultimate` branch: the port's source code
- [Web installer](https://digdat0.github.io/nxcaa2014-installer/) ([source](https://github.com/digdat0/nxcaa2014-installer)): builds the SD card files from your own ISO, in your browser
- [Releases](../../releases): the latest test build

## Install a build

Easiest: use the [web installer](https://digdat0.github.io/nxcaa2014-installer/), which makes the SD card files from your own ISO. Or by hand:

1. Download the files from the latest release and unzip `nxcaa2014.zip`.
2. Copy `nxcaa2014.nro`, `deko3d_glsl.bin`, `deko3d_shaders.bin` and `renut.toml` to `/switch/nxcaa2014/` on the SD card.
3. Add your own game files to `/switch/nxcaa2014/game_root/`.

## Build from source

See [docs/building.md](docs/building.md).

## Credits and license

Built on [renut-nx](https://github.com/ChanseyIsTheBest/renut-nx) and its ultimate base by ChanseyIsTheBest, [ReXGlue](https://github.com/rexglue/rexglue-sdk), [reNut](https://github.com/masterspike52/reNut) and [Xenia](https://xenia.jp). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). GPL-3.0, see [LICENSE](LICENSE).

Not affiliated with Electronic Arts, the NCAA, Microsoft or Nintendo.
