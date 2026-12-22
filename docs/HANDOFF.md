# SD-1 / VFX port: handoff (2026-12-22)
Goal: Ensoniq VFX / SD-1 as an MPC plugin. SoniqVX (The Usual Suspects, alpha) is closed for now, so the engine is a port of MAME's (BSD-3) chips + Musashi (MIT).
If the SoniqVX source appears in dsp56300/gearmulator, reconsider.

## Done
- `src/engine/`: otis.h (ES5505), esp.h (ES5510), duart.h (68681), panel.h (display, lights, buttons), machine.cpp (wiring). MAME sources for reference in docs/mame-ref.
- `./build.sh x86|a64|arm32` -> build/<arch>/boot; `tests/boot.cpp` header lists its script words; `tests/analyse.py` gives pitch and levels.
- VFX OS 2.30 boots, buttons change pages, notes in by MIDI, 21 voices, 29762 Hz. Output bit-identical on x86, arm64, arm32 (one-note render).
- CPU, 8-note chord, one core, offline: Force 45%; Live III small core 37%, big core 12%. The effects chip (esp.h) is about 80% of it.

## ROMs (private/roms, git-ignored, never ship)
- VFX set complete. u15.bin is the user's dump with its one-byte shift undone (drop the first byte, append FF): SHA-1 matches MAME's corrected u58/u35.
- SD-1/32 v4.10 firmware matches MAME. Missing: u37.bin, u38.bin. SD-1 mode is written but has never been run.

## Next
1. esp.h: pre-decode or compile the microprogram, checked bit for bit against today's output.
2. Not compared with SoniqVX or real hardware yet. MAME marks these machines "imperfect sound".
3. Musashi keeps its CPU state in a global: two instances on different threads would clash. Must be fixed before it is a plugin.
4. Resample 29762 Hz to the host rate; save battery RAM with the project; skip the 4 s boot with a snapshot.
5. SDK plugin shell (~/mpc-plugin-builder-sdk-next, template mpc-vst-weasel208), then the skin.
Not under a git commit yet. Nothing installed on any device.
