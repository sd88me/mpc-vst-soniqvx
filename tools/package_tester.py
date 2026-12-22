#!/usr/bin/env python3
"""Zips the built plugin for testers: dist/VFX-Beta-<version>-tester.zip. Never contains ROMs."""
import json, os, zipfile, zlib
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); NAME = "sd88me - VST - VFX Beta"; SRC = ROOT + "/build/" + NAME
ver = json.load(open(SRC + "/plugin.json"))["version"]
INSTALL = """VFX Beta %s - test version for Akai MPC standalone
==================================================

A VFX synthesizer emulation built on MAME's chip models. It needs your own ROM
dumps; none are included. Please don't ask for them or share them with this zip.

YOU NEED
- An MPC with MPC OS 3.10.1 or later. Tried on an MPC Live III. Older (32-bit)
  models have a build in here too, but it has not been run in MPC on one yet:
  it may load the CPU heavily and click.
- A drive the MPC can read (SD card, USB or internal).

INSTALL
1. Unzip on your computer.
2. Copy the whole folder "%s" into a folder called
   "VST2 Plugins" at the top level of the drive (create it if it isn't there).
3. Put your ROM files in the "vfx-roms" folder inside the plugin folder.
   File names don't matter; they are recognised by size and contents:

     VFX OS 2.30, low       64 KB   CRC-32 6a93f5b4
     VFX OS 2.30, high      64 KB   CRC-32 86994661
     u14 wave ROM          512 KB   CRC-32 85592299
     u15 wave ROM          512 KB   CRC-32 a7deec02  (or c0055975)
     u16 wave ROM          512 KB   CRC-32 c3ddaf95

   If one is missing, the display says which.

4. On the MPC: Preferences > Enhancements > External Plugin Support: ON.
5. Restart the MPC, then add "VFX Beta" to a plugin track. It takes a few
   seconds to start, like the real one.

UPDATING: replace the plugin folder, but keep your "vfx-roms" folder: it holds
your ROMs and your favourites.
REMOVING: delete the plugin folder and restart.

GOOD TO KNOW
- Switching to another sound drops unsaved edits. WRITE on the PANEL tab stores
  a sound inside that MPC project.
- Tap PANEL again for its second page.
- Voice settings follow the selected voice, so they can't be automated.
- Effects take up to a second to load.
- +FAV on the PLAY tab names and saves a sound; it then appears in the MPC's
  PRESET menu, in every project (64 at most). -FAV deletes the one in use.

PLEASE REPORT
- Your MPC model and OS version.
- Clicks, and roughly how many notes were held.
- Pages that look wrong or controls that do nothing (a photo helps).
- Whether edits are still there after saving and reopening a project.
- If you know the real VFX: which sounds or effects are off.
Save your work first: this is a test version.
""" % (ver, NAME)
BSD = """Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
   disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
   disclaimer in the documentation and/or other materials provided with the distribution.
3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
   products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
"""
r = open(ROOT + "/third_party/Musashi/readme.txt", encoding="utf-8", errors="replace").read(); mit = r[r.index("Copyright © 1998-2001"):r.index("AVAILABILITY:")].strip()
LICENCES = "VFX Beta contains code from these projects.\n\nMAME (BSD-3-Clause), ported and changed for this plugin\n  es5506.cpp: copyright Aaron Giles\n  es5510.cpp: copyright Christian Brunschen\n  esqpanel.cpp, esqvfd.cpp: copyright R. Belmont, Parduz\nThe plugin's own code: copyright sd88me, same licence.\n\n" + BSD + "\n\nMusashi 68000 emulator (MIT)\n\n" + mit + "\n\n\nAkai MPC plugin SDK: see LICENSE-MPC-SDK.txt in the plugin folder.\nLettering on the pages, as pictures only (SIL Open Font License 1.1): Titillium Web, (c) Accademia di Belle Arti di Urbino and contributors; Liberation Sans, (c) Red Hat, Inc.\n\nNot affiliated with or endorsed by the maker of the original instrument, or by Akai.\n"
files = sorted(os.path.relpath(os.path.join(d, f), SRC) for d, _, fs in os.walk(SRC) for f in fs)
for f in files:    # only known kinds of file, and in vfx-roms nothing but the note
    assert f.endswith((".png", ".json", ".xml", ".txt")) or f in ("VST/vfxbeta-arm32.so", "VST/vfxbeta-arm64.so"), "unexpected file: " + f
    assert not f.startswith("vfx-roms/") or f == "vfx-roms/README.txt", "ROM folder is not empty: " + f
os.makedirs(ROOT + "/dist", exist_ok=True); out = ROOT + "/dist/VFX-Beta-%s-tester.zip" % ver
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    z.writestr("INSTALL.txt", INSTALL.replace("\n", "\r\n")); z.writestr("LICENCES.txt", LICENCES.replace("\n", "\r\n"))
    for f in files: z.write(SRC + "/" + f, NAME + "/" + f)
print(out, os.path.getsize(out), len(files) + 2)
