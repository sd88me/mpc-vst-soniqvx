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

## Next
1. Save battery RAM and state with the project; skip the 4 s boot with a snapshot.
2. SDK plugin shell (~/mpc-plugin-builder-sdk-next, template mpc-vst-weasel208), then the skin.
3. Not compared with SoniqVX or real hardware yet. MAME marks these machines "imperfect sound".
Local git only, no remote. Nothing installed on any device.
