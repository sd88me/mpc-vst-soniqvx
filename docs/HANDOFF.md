# SD-1 / VFX port: handoff (2026-12-22)
Goal: Ensoniq VFX / SD-1 as an MPC plugin. SoniqVX (The Usual Suspects, alpha) is closed for now, so the engine is a port of MAME's (BSD-3) chips + Musashi (MIT).
If the SoniqVX source appears in dsp56300/gearmulator, reconsider.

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
2. On the Live III: 0.2.0, the editor (user: "so far so good"; 0.1.0 is in /nvme/plugin-backups). Built and tested offline only: **0.3.0** = favourites, PRESET menu, naming keyboard, Sounds tile.
   The Live III was off on 2026-12-22 evening. Install (ask first): copy the build folder beside the old one, keep vfx-roms/ (ROMs and vfx-favourites.dat), swap with MPC stopped.
   To check there: envelope dragging, pop-up lists, RangedEnabling knobs (WAVE, EFFECTS), CPU with chords, project reopen; for 0.3.0: keyboard taps, PRESET menu listing and following (the plugin sets the current program itself when a sound is chosen, new for our ports), Sounds tile.
   version.xml uiversion must stay 0.1.0.0. validate.py: the "cuts through" warnings are the pop-up lists and the keyboard lying over the page.
3. Tester pack: `python3 tools/package_tester.py` -> dist/VFX-Beta-0.2.0-tester.zip (git-ignored, no ROMs, INSTALL.txt + LICENCES.txt). Given to the user 2026-12-22.
   ROMs are never put in a shared pack (the user asked; declined). Offered instead: a ROM checker script for testers, not built.
4. Not compared with SoniqVX or real hardware yet. MAME marks these machines "imperfect sound". SD-1 mode has never run (u37, u38 missing).
Local git only, no remote. Not installed on the Force.
