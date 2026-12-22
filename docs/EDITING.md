# Editing a VFX program from outside the panel (measured on OS 2.30, 2026-12-22)
Source: VFX Musician's Manual, Appendix A (archive.org, ensoniq-vfx-manual). Measured with `tests/probe.cpp` and `tests/sweep.cpp` (needs the user's ROMs).
- SysEx reception is OFF by default (MIDI Control page 2). Turning it on changes RAM 0x86FA and 0xCE0B from 0 to 1; which of the two is the setting is not tested.
- Parameter change: `F0 0F 05 00 <channel> 00` then, every byte as two nibbles (high first): `01 voice page slot valueHi valueLo`, `F7`. 19 bytes, about 6 ms. Negative values as 16 bit. A bad one is answered with message type 01; a good one is silent and leaves the display alone.
- Dump request: command 05, nibbled. Answer: type 02, 530 bytes nibbled.
- Current program: RAM 0x87A4 = program number, 0x87A5..7 = 24-bit pointer. Byte i of the program is at pointer + 2*i (every second byte). An edited program is at 0xA418 (its odd bytes hold the original).
- Offsets as in the manual, section 4.1 (voice = 83 bytes x 6; name at 498; globals 509..518; effect parameters 519..526, mixes 527, 528, effect type 529). 96 of 98 table entries confirmed; wave name and class also reset bytes 76 and 77.
- Ranges: levels and cutoffs 0..127, times 0..99, amounts -127..127 (keyboard tracking of times, pitch mod and effect amounts differ), mod sources 0..15, wave 0..108, wave class 0..10.
- First wave of each class: 0 15 23 29 34 47 63 80 103 108 109.
- Env initial level carries bit 7 as a flag: mask it when reading. Changing the effect type loads that effect's own defaults.

- RAM 0xCE0B is the SysEx switch (0x86FA is not). Voices 2..6: same slots with the voice number in the message, byte + 83 * voice. A change is heard on a note already sounding.
- Speed: a message lands about 7 ms after it was sent; the first edit of a sound takes 40 ms (it is copied). After an effect change the firmware is deaf for up to a second.
- QUIRK: an effect setting (pages 29..31) as the FIRST edit of a sound is lost (the type is even loaded, but not stored). The plugin first resends the cutoff unchanged.
- Once edited, RAM 0x87A4 is 255: the plugin remembers the number, or finds it by name after a project load.
- Pages 13/0 and 14/0 are one setting (4 poles in all): bit 0 = 3 + 1 instead of 2 + 2, bit 1 = filter 2 low pass. Semitone and octave are stored as one total.
- Voice on / off: page 38, slot = voice, in the patch chosen (bytes 509..512 are the four voice masks). Patch select: MIDI controller 70, 0..31, 32..63, 64..95, 96..127 = 00, 0*, *0, ** (checked against the VFX's own page: `edit_test <so> patches`).
- Sounds: 60 internal, program change 0..59; number n is at 0x3C8 + 1060 * (n % 30) + n / 30, every second byte. No ROM banks on this model.
- `tools/params.py` holds every setting with range, page, slot, byte and the VFX's own display scale; it writes `src/edit_params.h`. `tests/edit_test.cpp voices|effects|sounds` checks all of them through the .so.
- A whole sound: message type 02 with 530 bytes nibbled (1067 bytes, 0.35 s). It lands in the edit buffer, the 60 sounds stay untouched, and the WRITE page opens; until EXIT (button 50) is pressed the VFX ignores program changes. `tests/onedump.cpp`.
