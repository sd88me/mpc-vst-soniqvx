#!/usr/bin/env python3
"""The Sounds mode tile and Track Edit icon, in the style of the other SD88ME instruments -> browser_images/. Needs ~/sd88me-tiles and docs/skin-preview/play.png."""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.expanduser("~/sd88me-tiles"))
import make_tiles
from PIL import Image
os.makedirs(ROOT + "/build", exist_ok=True); PAGE = ROOT + "/build/tile_bg.png"; Image.open(ROOT + "/docs/skin-preview/panel1.png").crop((0, 110, 1280, 738)).save(PAGE)
VFX = dict(id="vfx", ratio=(5, 4), accent=(60, 200, 168), bg=PAGE, bg_crop=dict(focus=(0.45, 0.2), zoom=1.7, dim=0.55),
           word=dict(type="font", font=ROOT + "/tools/fonts/TitilliumWeb-SemiBold.ttf", text="SoniqVX", colour=(92, 255, 214), tracking=0.12, skew=0.2, w=0.86, h=0.46), icon=dict(focus=(0.18, 0.2), zoom=3.4))
tile, icon, info = make_tiles.make(VFX, ROOT + "/browser_images"); print("icon", info)
