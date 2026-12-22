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
- Not tested: how a change sounds on a note already playing; voices 2 to 6; every effect type's own slots.
