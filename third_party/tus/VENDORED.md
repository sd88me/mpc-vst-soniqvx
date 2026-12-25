# The Usual Suspects' Ensoniq emulation (GPL-3.0, LICENSE.md)

From https://github.com/dsp56300/gearmulator at 94828e642a313eaacedf463c07267250b64b75c5 (asmjit from its dsp56300 submodule, f0c3a00c).
Only the chips, the board (SoniqVX core) and what they include; none of the plugin framework.

| here | upstream |
|---|---|
| ensoniqCommon/ | source/enzo/common/ensoniqCommon |
| soniqVx/soniqVxCore.* | source/enzo/soniqvx/soniqVxLib |
| hardwareLib/mc68681.* | source/framework/hardwareLib |
| samplerLib/ | source/framework/samplerLib (the floppy images the board can read) |
| mc68k/ | source/cpu/mc68k |
| custom_chips/ | source/ronaldo/custom_chips (jit*.h) |
| asmjit/ | source/cpu/dsp56300/source/asmjit (zlib) |

Changed here: `visit()` / `restored()` for the project snapshot in es550x.hpp, mc68681.h, es5510.hpp, soniqVxCore.hpp (2026-12-25).
Speed (VFX Beta): `VFXMcu::run()` runs the CPU to the next audio sample instead of clocking the chips after every instruction.
Also ensoniqCommon/floppy_image.cpp reads its file with stdio instead of baseLib.
