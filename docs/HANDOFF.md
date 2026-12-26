# SD-1 / VFX port: handoff (2026-12-25)
**Branch `tus-engine`: the engine is now The Usual Suspects' SoniqVX board (third_party/tus, GPL-3.0); the plugin and skin are unchanged.**
`src/engine/machine.cpp` adapts it to the old Machine interface. `VFXMcu::run()` (ours) runs the CPU to the next audio sample:
on a PC idle 14% -> 1.4% of a core, 12 notes 6% -> 3.3% (with LTO). Against SoniqVX 2.2.31, 60 sounds: median level difference 0.02 dB.
Open: not yet run or timed on an MPC; projects saved by 0.3.0 ("SDX1" state) are not read; arm32 has no effects JIT;
profile-guided build would need a profile from the device (PC gain was small). The notes below on otis.h / esp.h are history (main).

Goal: Ensoniq VFX / SD-1 as an MPC plugin. SoniqVX (The Usual Suspects, alpha) is closed for now, so the engine is a port of MAME's (BSD-3) chips + Musashi (MIT).
If the SoniqVX source appears in dsp56300/gearmulator, reconsider.

## 0.4.0: SoniqVX look (branch tus-engine, 2026-12-25)
- tools/make_skin.py: header (display + six voices with wave names) on every editor page, ENV tab, brand strip on PLAY (tools/art/).
  Panels are drawn at their final place; each page's own drawing and controls are a layer over them (`dy`).
- Six parameters appended (vw1..vw6, P_VWAVE): the voices' wave names. PANEL moved to tab index 7.
- Previews: `build/x86/edit_test build/so-x86/vfx.so dump 0 0 && python3 tools/preview.py` (needs VFX_ROMS).
- Not run in MPC: eight tabs, the number boxes' drag, touch sizes on ENV, the 6 wave-name labels.

## Done
- `src/engine/`: otis.h (ES5505), esp.h (ES5510), duart.h (68681), panel.h (display, lights, buttons), machine.cpp (wiring). MAME sources for reference in docs/mame-ref.
- `./build.sh x86|a64|arm32` -> build/<arch>/boot; `tests/boot.cpp` header lists its script words; `tests/analyse.py` gives pitch and levels.
- VFX OS 2.30 boots, buttons change pages, notes in by MIDI, 21 voices, 29762 Hz. Output bit-identical on x86, arm64, arm32 (one-note render).
- CPU, 8-note chord, one core, offline: see below. The effects chip is still the largest part.
- `esp.h` is pre-decoded. `tests/ref/esp_ref.h` is the plain port and `tests/esp_test.cpp` compares them on random programs: ALWAYS run it after touching esp.h
  (30 presets sounded identical while two real bugs were present). Real effect programs are mostly MOV + MAC, and MACH (reg 243) is a common operand.
- `engine.h`: host-rate output (29762 Hz -> 44.1/48 kHz, residue about -90 dB). `tests/multi.cpp`: four engines moved between threads give identical output.
  Musashi's state is thread-local; call Machine::enter()/leave() around tick() (Engine::render does).
- CPU: Force 45% -> 33%, Live III small core 37% -> 26%, big core 12% -> 8%.

## ROMs (private/roms, git-ignored, never ship)
- VFX set complete. u15.bin is the user's dump with its one-byte shift undone (drop the first byte, append FF): SHA-1 matches MAME's corrected u58/u35.
- SD-1/32 v4.10 firmware matches MAME. Missing: u37.bin, u38.bin. SD-1 mode is written but has never been run.

## Plugin ("VFX Beta", uid VfxB)
- `src/VfxPlugin.cpp`: audio thread runs the machine; a worker loads ROMs, boots (3.4 s of machine time at full speed) and tells the MPC what the display and lamps show.
  Parameters are frozen in the order at the top of the file; `tools/make_skin.py` uses the same numbers. All MIDI goes to channel 1; program changes are dropped.
- Display = 80 film strip pictures on 80 parameters (MPC cuts live text at 31 characters and has no fixed-width font).
- `roms.h` finds ROMs by CRC in `vfx-roms/` whatever their names, and repairs the old one-byte-late u15 dump.
- Project state = Machine::save (about 44 KB, everything but the 2 MB echo memory). `tests/snapshot.cpp`: a restored machine plays on identically.
- `./build-plugin.sh` -> `build/sd88me - VST - VFX Beta/` (no ROMs inside). `tests/plugin_test.cpp` drives the .so like the MPC; compare displays with all(), names blink.
- Passed on x86 and on the Force (from /tmp, outside MPC). Force: average 0.94 ms of a 2.90 ms block, worst 3.53, 36 blocks over 2 ms, at normal priority with MPC running: watch for clicks.
  A suspect: the firmware clears the 2 MB echo memory when effects change (esp.h, hostWrite 0x12).

## Editor
tools/params.py = every parameter once (append only); tools/make_skin.py = the pages; tools/preview.py [list | kb_open] draws them with values from `edit_test <so> dump <sound> <voice>`; tools/make_tile.py = browser_images (needs ~/sd88me-tiles).
Edits live in the project; WRITE on the PANEL tab stores a sound among the 60 of that project. Voice settings are not automatable (they follow the selected voice).

## Favourites (src/favourites.h)
64 sounds of 530 bytes in vfx-roms/vfx-favourites.dat (VFX_FAVS in tests), shared by all instances. They are the VST programs 1..64; program 0 = "Current Sound". A pick is sent as the VFX's own program dump, then EXIT.
+FAV under the name of the favourite in use replaces it; the first letter typed replaces the name offered. -FAV removes the one in use. The program MPC re-picks within 2 s of a project load is ignored: the project's sound wins.

## Tests
`./build-plugin.sh test && tests/run.sh` runs edit_test, plugin_test, host_sim and skin_check together. host_sim warns about silence: it does not wait for the boot.
After touching the engine also run `./build.sh x86` and multi, snapshot, esp_test, resample_test.

## Next
1. On the Live III since 2026-12-22, plays; the user confirmed the panel shows after the skin fix (tests/skin_check.py guards the two forms MPC rejects).
2. 0.3.0 is on the Live III (2026-12-23; 0.2.0 in /nvme/plugin-backups, tar + folder). Checked there through the remote: Sounds tile, sounds, naming keyboard, PRESET menu both ways, -FAV, envelope and knob drags, wave and effect lists, all ten effect knobs, project reopen with edits, no restarts.
   CPU with a 12-note chord: busiest audio thread 15% of a core. Not checked: by ear, Q-Links by hand, several instances, the Force.
   The MPC never shows a control with RangedEnabling/n/n (a range of one value): use IndexedEnabling (make_skin.py does). 0.2.0 has that fault on the tenth effect knob.
   version.xml uiversion must stay 0.1.0.0. validate.py: the "cuts through" warnings are the pop-up lists and the keyboard lying over the page.
3. Tester pack: `python3 tools/package_tester.py` -> dist/VFX-Beta-<version>-tester.zip (git-ignored, no ROMs, INSTALL.txt + LICENCES.txt). 0.2.0 given to the user 2026-12-22, 0.3.0 on 2026-12-23.
   ROMs are never put in a shared pack (the user asked; declined). Offered instead: a ROM checker script for testers, not built.
4. Not compared with SoniqVX or real hardware yet. MAME marks these machines "imperfect sound". SD-1 mode has never run (u37, u38 missing).
Local git only, no remote. Not installed on the Force.

## 2026-12-26: published
Public repo github.com/sd88me/mpc-vst-sd1 (branch main = local tus-engine), pre-release v0.4.0 with the tester zip. 0.4.0 installed on the Live III
(0.3.0 backed up in /nvme/plugin-backups/vfxbeta-0.3.0-20261226.tar); not yet opened on a track.

## 0.4.1: renamed to SoniqVX
The user asked for TUS's name. Name, folder, zip and tile say SoniqVX; repo is sd88me/mpc-vst-soniqvx. Kept: uid VfxB, vfxbeta-*.so, vfx-roms/, vfx-favourites.dat
(saved projects and user data). Local folder is still ~/mpc-vst-sd1.

## 1.0.0 (2026-12-26): first proper release, Gen2 only
`release/release.sh` (MPC_VST = current mpc-vst-plugins worktree). Catalog entry catalog/plugins/soniqvx.json. Seen on the Live III: loads, PLAY and ENV
draw, ENV number drag works. Not checked: sound by ear, other tabs, project save/reopen, Gen1/Force. No tested.json yet (needs the user's own test).

Force speed test (32-bit interpreter, engine alone, MPC running, one A17 core): idle 50%, 1 note 55%, 12 notes 64% (two unpinned runs and one pinned agree). Feasible; not yet run inside MPC on a Force.

1.0.0 on the Force (192.168.1.187, /sdcard/VST2 Plugins, stock 5.0.18 userland, 2026-12-26): loads, PLAY draws. Plugin runs on one MPC AudioWorker: that thread 62% of a core idle, 71% with 12 notes. Not checked by ear (clicks). Gen1 not released.

## 1.0.1: Gen1 / Force added (user asked, 2026-12-26)
Same code, release now has armv7 and aarch64 zips. Only the Force was tried on 32-bit; no Gen1 MPC, no MPC OS 3.9.1.
