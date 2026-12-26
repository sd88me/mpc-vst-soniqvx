# SoniqVX for MPC

A VFX synthesizer emulation for Akai MPC standalone (MPC OS 3.10.1 or later), as a VST2 plugin. The engine is The Usual Suspects' SoniqVX
emulation (from [gearmulator](https://github.com/dsp56300/gearmulator)), under this project's own MPC screens. **You need your own ROM dumps; none are included.**

This is an unofficial port by sd88me. Releases up to 0.4.0 were called "VFX Beta".

![PLAY](docs/screenshots/play.png)
![ENV](docs/screenshots/env.png)

- Tabs: PLAY, WAVE, ENV (all three envelopes), FILTER, OUTPUT, MOD, EFFECTS, and PANEL (the original front panel, two pages).
- Every voice, sound and effect setting, read back from the synth's own memory. Edits are saved in the MPC project.
- Favourites: +FAV names and saves a sound (64 at most), and it appears in the MPC's PRESET menu in every project.
- For Gen2 MPCs (64-bit, such as the Live III) and, from 1.0.1, Gen1 MPCs and the Force (32-bit).
- **On Gen1 and the Force it is heavy:** one copy takes about two thirds of one CPU core (measured on a Force). Expect one instance, and clicks
  if other heavy plugins run beside it.
- Checked on an MPC Live III and a Force: it loads and draws. Please report anything that sounds wrong.
- Projects saved with 0.3.0 keep their favourites, but not their edits.

## Install
Use the Open MPC [Plugin Manager](https://github.com/open-mpc/plugin-manager), or download from
[Releases](https://github.com/sd88me/mpc-vst-soniqvx/releases): unzip `SoniqVX-<version>-mpc-sdk.zip` and copy the folder into `VST2 Plugins`
on a drive. Then add your ROMs, turn on External Plugin Support and restart the MPC.

## ROMs
Put these in `vfx-roms/` inside the plugin folder, under any names (no ROMs are provided here, so please don't ask for them):

| What | Size | CRC-32 |
| --- | --- | --- |
| VFX OS 2.30, low | 64 KB | `6a93f5b4` |
| VFX OS 2.30, high | 64 KB | `86994661` |
| u14 | 512 KB | `85592299` |
| u15 | 512 KB | `a7deec02` (or the older dump, `c0055975`) |
| u16 | 512 KB | `c3ddaf95` |

## Build
- `./build-plugin.sh` makes `build/sd88me - VST - SoniqVX/`; `./build-plugin.sh test` only the x86 library for the tests.
- `tests/run.sh` runs the offline checks (needs ROMs in `private/roms/`).
- `release/release.sh` makes the release zips in `dist/release/`, and stops if a ROM is in them.

Start with [docs/HANDOFF.md](docs/HANDOFF.md); [docs/EDITING.md](docs/EDITING.md) explains how the synth takes edits.

## Licence
GPL-3.0 ([LICENSE.md](third_party/tus/LICENSE.md)), because the engine is (see [third_party/tus/VENDORED.md](third_party/tus/VENDORED.md)).
Whoever gets the plugin must be able to get this source; the tester zip carries it. Details in [LICENCES.txt](LICENCES.txt).
Not affiliated with The Usual Suspects, the maker of the original instrument, or Akai.
