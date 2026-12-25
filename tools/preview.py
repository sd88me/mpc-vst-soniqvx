#!/usr/bin/env python3
"""Draws skins/TUI.json as the MPC should show it, with the values in build/values.txt (tests/edit_test dump). preview.py [list to open] -> docs/skin-preview/"""
import json, os, re, sys
from PIL import Image, ImageDraw, ImageFont
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, ROOT + "/tools"); import params as E
V = {int(a): (float(b), c) for a, b, c in (l.rstrip("\n").split("\t") for l in open(ROOT + "/build/values.txt"))}; pics = {}
def pic(n):
    if n not in pics: pics[n] = Image.open(ROOT + "/skins/" + n).convert("RGBA")
    return pics[n]
def font(px): return ImageFont.truetype(ROOT + "/tools/fonts/TitilliumWeb-SemiBold.ttf", int(px))
t = json.load(open(ROOT + "/skins/TUI.json"))["pageData"]; parts = {c["key"]: c["value"] for c in t["componentDefinitions"]["localComponentDefinitions"]}
if sys.argv[1:] == ["kb_open"]: V[E.P("kb_open")] = (1, "")
elif len(sys.argv) > 1: V[E.P("open")] = ((E.LISTS.index(sys.argv[1]) + 1) / len(E.LISTS), "")
def seen(k, par):
    if k["bounds"]["whenVisible"] == "WhenFocussed": return False
    for h in k["bounds"].get("additionalInvalidatingHandles", []):
        a = h.split("/"); n = int(a[-2]); x = round(V[int(a[-1].split()[1])][0] * (n - 1))
        if not (x == int(a[1]) if a[0].startswith("I") else int(a[1]) <= x <= int(a[2])): return False
    return True
def draw(im, kids, ox, oy, outer=None):
    d = ImageDraw.Draw(im)
    for k in kids:
        c, dt = k["componentData"], k["componentData"]["data"]; m = k["handle remapping"]["map"]; par = int(m[0]["value"].split()[1]) if m else outer
        if not seen(k, par): continue
        x, y, w, h = map(int, k["bounds"]["bounds"].split()); x += ox; y += oy; T = c["type"]; n = V.get(par, (0, ""))
        if T in parts: draw(im, parts[T]["componentsData"], x, y, par)
        elif T == "Image": p = pic(dt["image"]); f = round(n[0] * (dt["numFrames"] - 1)) if dt["imageType"] == "FilmStrip" else 0; p = p.crop((0, f * h, w, f * h + h)); im.paste(p, (x, y), p)
        elif T == "Knob" and dt["knobType"] == "FilmStrip": f = round(n[0] * (dt["numFrames"] - 1)); p = pic(dt["filmStrip"]).crop((0, f * h, w, f * h + h)); im.paste(p, (x, y), p)
        elif T == "Button": g = dt["numButtonsInGroup"]; on = (round(n[0] * (g - 1)) if g > 1 else round(n[0])) == dt["buttonId"]; p = pic(dt["onImage" if on else "offImage"]); im.paste(p, (x, y), p)
        elif T == "Label": d.text((x + w / 2, y + h / 2), n[1], font=font(dt["textStyle"]["font"]["height"] / 1.35), fill=(92, 255, 214), anchor="mm")
        elif T == "Envelope":
            g = lambda q: V[int(dt["pitchEnvelope%sHandle" % q].split()[1])][0]; X = 0; P = [(0, g("Level1"))]
            for a, b in (("Delay", "Level2"), ("Attack", "Level3"), ("Decay", "Sustain"), ("Release", "Level5")): X += .25 * g(a); P.append((X, g(b)))
            P = [(x + a * w, y + (1 - b) * h) for a, b in P]; d.line(P, fill=(92, 255, 214), width=3); [d.ellipse([a - 12, b - 12, a + 12, b + 12], outline=(92, 255, 214), fill=(6, 14, 16), width=3) for a, b in P]
names = [x["tabName"] for x in t["tabs"] if x["fnKeySubIndex"] == 0]; os.makedirs(ROOT + "/docs/skin-preview", exist_ok=True)
for tab in t["tabs"]:
    im = Image.new("RGB", (1280, 800)); d = ImageDraw.Draw(im); draw(im, tab["componentDefinition"]["componentsData"], 0, 110)
    for x, a, b in ((18, "TRACK", "Plugin 001"), (370, "PLUGIN", "VFX Beta"), (722, "PRESET", "Default")): d.text((x, 38), a, font=font(16), fill=(150, 155, 162), anchor="lm"); d.text((x, 72), b, font=font(28), fill=(230, 230, 230), anchor="lm")
    for i, n in enumerate(names): d.text(((i + .5) * 1280 / len(names), 770), n, font=font(20), fill=(230, 230, 230), anchor="mm"); i == tab["fnKeyIndex"] and d.rectangle([(i + .5) * 1280 / len(names) - 60, 740, (i + .5) * 1280 / len(names) + 60, 744], fill=(230, 30, 62))
    im.save(ROOT + "/docs/skin-preview/%s%s%s.png" % (tab["tabName"].lower(), tab["fnKeySubIndex"] + 1 if tab["tabName"] == "PANEL" else "", "_" + sys.argv[1] if len(sys.argv) > 1 else ""))
