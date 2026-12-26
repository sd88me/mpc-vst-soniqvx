#!/usr/bin/env python3
"""Zips the built plugin for testers: dist/SoniqVX-<version>-tester.zip. Never contains ROMs."""
import json, os, subprocess, zipfile, zlib
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); NAME = "sd88me - VST - SoniqVX"; SRC = ROOT + "/build/" + NAME
ver = json.load(open(SRC + "/plugin.json"))["version"]
INSTALL = """SoniqVX %s - test version for Akai MPC standalone
==================================================

A VFX synthesizer emulation built on The Usual Suspects' SoniqVX. It needs your own
ROM dumps; none are included. Please don't ask for them or share them with this zip.

YOU NEED
- An MPC with MPC OS 3.10.1 or later. This version has not been run inside MPC
  yet (the engine alone was speed-tested on an MPC Live III). Older (32-bit)
  models have a build in here too: it may load the CPU heavily and click.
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
5. Restart the MPC, then add "SoniqVX" to a plugin track. It takes a few
   seconds to start, like the real one.

COMING FROM "VFX Beta" (0.4.0 or older): this is the same plugin under a new
name. Move your "vfx-roms" folder from "sd88me - VST - VFX Beta" into the new
folder, then delete the old folder. Don't keep both.

UPDATING: replace the plugin folder, but keep your "vfx-roms" folder: it holds
your ROMs and your favourites. Projects saved with 0.3.0 do not get their edits
back in this version.
REMOVING: delete the plugin folder and restart.

GOOD TO KNOW
- Switching to another sound drops unsaved edits. WRITE on the PANEL tab stores
  a sound inside that MPC project.
- Tap PANEL again for its second page.
- ENV shows all three envelopes: drag a number up or down, or drag the graph.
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
LICENCES = open(ROOT + "/LICENCES.txt").read()
GPL = open(ROOT + "/third_party/tus/LICENSE.md").read()
# GPL: the source goes with the build. Only committed files (ROMs are never committed), and only if nothing is uncommitted.
assert not subprocess.check_output(["git", "-C", ROOT, "status", "--porcelain", "--untracked-files=no"]).strip(), "commit first: the source in the zip must match the build"
source = subprocess.check_output(["git", "-C", ROOT, "archive", "--format=tar.gz", "--prefix=vfx-beta-source/", "HEAD"])
files = sorted(os.path.relpath(os.path.join(d, f), SRC) for d, _, fs in os.walk(SRC) for f in fs)
for f in files:    # only known kinds of file, and in vfx-roms nothing but the note
    assert f.endswith((".png", ".json", ".xml", ".txt")) or f in ("VST/vfxbeta-arm32.so", "VST/vfxbeta-arm64.so"), "unexpected file: " + f
    assert not f.startswith("vfx-roms/") or f == "vfx-roms/README.txt", "ROM folder is not empty: " + f
os.makedirs(ROOT + "/dist", exist_ok=True); out = ROOT + "/dist/SoniqVX-%s-tester.zip" % ver
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    z.writestr("INSTALL.txt", INSTALL.replace("\n", "\r\n")); z.writestr("LICENCES.txt", LICENCES.replace("\n", "\r\n"))
    z.writestr("LICENSE-GPL-3.0.txt", GPL.replace("\n", "\r\n")); z.writestr("source.tar.gz", source)
    for f in files: z.write(SRC + "/" + f, NAME + "/" + f)
print(out, os.path.getsize(out), len(files) + 4)
