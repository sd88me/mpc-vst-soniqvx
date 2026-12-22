#!/usr/bin/env python3
"""The plain working screen: skins/TUI.json, Q-Links.json and pictures; --preview writes build/preview-*.png. Parameter numbers: src/VfxPlugin.cpp."""
import json, os, re, shutil, sys
from PIL import Image, ImageDraw, ImageFont
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = ROOT + "/skins"
VALUE, VOLUME, BUTTON, CELL, LAMP = 0, 1, 2, 66, 146
W, H, S = 1280, 628, 3
BODY, KEY, EDGE, INK, GLASS, VFD, RED = (38, 40, 44), (62, 65, 71), (92, 96, 104), (226, 228, 230), (6, 14, 16), (92, 255, 214), (255, 58, 44)
CW, CH, X0, ROWS = 30, 46, 40, (70, 122)
SOFT = [(58, 90, 8), (42, 490, 8), (43, 890, 8), (50, 90, 184), (44, 490, 184), (45, 890, 184)]    # button, x, y
LAMP_OF = {52: 15, 53: 13, 54: 7, 55: 14, 56: 6, 57: 4, 46: 12, 47: 3, 48: 11, 49: 2, 35: 10, 34: 1, 25: 9, 8: 5, 30: 0, 31: 8}
ARROWS = {"up": 1, "down": -1}
def font(px): return ImageFont.truetype(ROOT + "/tools/fonts/TitilliumWeb-SemiBold.ttf", int(px * S))
def B(x, y, w, h): return "%d %d %d %d" % (x, y, w, h)
def big(w, h, c): im = Image.new("RGBA", (w * S, h * S), c); return im, ImageDraw.Draw(im)
def save(im, name): im.resize((im.width // S, im.height // S), Image.LANCZOS).save(OUT + "/" + name, optimize=True); return name

def segments():
    t = open(ROOT + "/docs/mame-ref/esqvfd.cpp").read(); v = [int(x, 16) for x in re.findall(r"^\t0x([0-9a-f]{4}),", t, re.M)[:64]]
    assert len(v) == 64, len(v); extra = {"!": 1 << 3 | 1 << 12, "%": 0x90 | 1, "&": 0xc227 & ~2 | 1 << 11, ",": 1 << 4, ":": 1 << 12 | 1 << 3, ";": 1 << 4 | 1 << 3, "?": 1 << 2 | 1 << 1 | 1 << 14 | 1 << 10}
    for c, b in extra.items():
        if not v[ord(c) - 32]: v[ord(c) - 32] = b
    return v
def cells():
    """128 frames: 64 characters, plain then underlined, drawn from the display's own segments"""
    L, R, T, M, D, C = 6, 24, 6, 20, 34, 15
    seg = {0: (L, T, L, M), 1: (R, T, R, M), 2: (L, T, R, T), 3: (C, T, C, M), 4: (C, M, L, D), 5: (R, M, R, D), 6: (L, T, C, M), 7: (R, T, C, M),
           9: (L, D, R, D), 10: (C, M, C, D), 11: (C, M, R, D), 13: (L, M, L, D), 14: (C, M, R, M), 15: (L, M, C, M)}
    strip = Image.new("RGB", (CW, CH * 128), GLASS)
    for f in range(128):
        im, d = big(CW, CH, GLASS + (255,)); bits = segments()[f % 64]
        for b, (x0, y0, x1, y1) in seg.items():
            if bits >> b & 1:
                dx, dy = (x1 > x0) - (x1 < x0), (y1 > y0) - (y1 < y0); k = 1.3
                sl = lambda x, y: (x + (M - y) * .12) * S
                d.line([sl(x0 + dx * k, y0 + dy * k), (y0 + dy * k) * S, sl(x1 - dx * k, y1 - dy * k), (y1 - dy * k) * S], fill=VFD, width=int(2.6 * S))
        if bits >> 12 & 1: d.ellipse([25 * S, 33 * S, 28 * S, 36 * S], fill=VFD)
        if f >= 64: d.rectangle([3 * S, 40 * S, 27 * S, 42.5 * S], fill=VFD)
        strip.paste(im.convert("RGB").resize((CW, CH), Image.LANCZOS), (0, f * CH))
    strip.save(OUT + "/vfd.png", optimize=True)

def entry(name, typ, data, b, param=None, focus="No", when="Always"):
    return {"version": 2, "componentData": {"version": 1, "name": name, "type": typ, "data": data},
            "handle remapping": {"version": 1, "map": [] if param is None else [{"key": "Data", "value": "Parameter %d" % param}]},
            "bounds": {"version": 1, "acceptsHWFocus": focus, "showWhenDataModelInvalid": "Show", "whenVisible": when, "boundsType": "Absolute", "bounds": b}}
def back(c="0"): return {"version": 1, "focussed": {"version": 1, "colour": c, "image": ""}, "unfocussed": {"version": 1, "colour": c, "image": ""}}
def comp(kids, actions=(), ignore=False, bg="0"):
    return {"version": 2, "actions": list(actions), "backgroundData": back(bg), "ignoreMousePresses": ignore, "disableCoarseDataWheel": False, "componentsData": kids}
def act(on, handler, extra=""): return {"version": 1, "onAction": on, "handler": handler, "handleName": "Data", "additionalData": extra}

class Page:
    def __init__(s, name):
        s.name, s.kids = name, []; s.im, s.d = big(W, H, BODY + (255,)); s.taps = []
        s.d.rectangle([20 * S, 60 * S, 1260 * S, 178 * S], fill=GLASS, outline=(18, 20, 22), width=2 * S)
        s.kids.append(entry("panel", "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": name + ".png"}, B(0, 0, W, H)))
        for i in range(80): s.kids.append(entry("cell %d" % i, "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": "vfd.png", "numFrames": 128, "handleName": "Data"}, B(X0 + i % 40 * CW, ROWS[i // 40], CW, CH), CELL + i))
        for n, x, y in SOFT: s.key(n, "", x, y, 300, 44)
    def text(s, t, x, y, px, anchor="mm", c=INK): s.d.text((x * S, y * S), t, font=font(px), fill=c, anchor=anchor)
    def key(s, n, label, x, y, w, h, px=17):
        slug = "k_%s_%dx%d" % (re.sub(r"\W+", "_", label.lower()) or "soft", w, h)
        for on in (0, 1):
            im, d = big(w, h, (0, 0, 0, 0)); d.rounded_rectangle([S, S, w * S - S, h * S - S], 6 * S, fill=(122, 128, 138) if on else KEY, outline=EDGE, width=S)
            ls = [""] if label in ARROWS else label.split("\n"); f = font(px)
            while max(f.getlength(l) for l in ls) > (w - 10) * S: px -= .5; f = font(px)
            for i, l in enumerate(ls): d.text((w * S / 2, h * S / 2 + (i - (len(ls) - 1) / 2) * (px + 3) * S), l, font=f, fill=INK, anchor="mm")
            if label in ARROWS: k = ARROWS[label]; d.polygon([((w / 2 + a * 13) * S, (h / 2 + b * k * 9) * S) for a, b in ((-1, 1), (1, 1), (0, -1))], fill=INK)
            save(im, slug + "_%d.png" % on)
        s.kids.append(entry("button %d" % n, "Button", {"version": 2, "onImage": slug + "_1.png", "offImage": slug + "_0.png", "buttonId": 1, "numButtonsInGroup": 1, "handleName": "Data", "gestureBehaviour": "Instant"}, B(x, y, w, h), BUTTON + n))
        s.taps.append((x, y, w, h))
        if n in LAMP_OF: s.kids.append(entry("lamp %d" % n, "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": "lamp.png", "numFrames": 2, "handleName": "Data"}, B(x + w // 2 - 15, y - 13, 30, 10), LAMP + LAMP_OF[n]))
    def grid(s, keys, x, y, w, h, gx, gy, cols):
        for i, (n, l) in enumerate(keys): s.key(n, l, x + i % cols * (w + gx), y + i // cols * (h + gy), w, h)
    def slider(s, label, p, x, y):
        s.text(label, x, y - 12, 16, "lm"); s.kids.append(entry(label.lower(), "slider", {"version": 1, "handleName": "Data"}, B(x, y, 340, 56), p, "Yes")); s.taps.append((x, y, 340, 56))
    def tab(s, i):
        save(s.im, s.name + ".png")
        for a in range(len(s.taps)):
            for b in range(a):
                (x, y, w, h), (u, v, q, r) = s.taps[a], s.taps[b]; assert x >= u + q or u >= x + w or y >= v + r or v >= y + h, ("overlap", s.name, s.taps[a], s.taps[b])
        for x, y, w, h in s.taps: assert x >= 0 and y >= 0 and x + w <= W and y + h <= H, ("off the page", x, y, w, h)
        return {"version": 1, "tabName": s.name.upper(), "fnKeyIndex": i, "fnKeySubIndex": 0, "componentDefinition": comp(s.kids, bg="ff26282c"), "qlinkBoundsData": []}

def main():
    if os.path.isdir(OUT): shutil.rmtree(OUT)
    os.makedirs(OUT); cells()
    im, d = big(30, 20, (0, 0, 0, 0))
    for i, c in enumerate(((74, 26, 24), RED)): d.rounded_rectangle([S, (i * 10 + 1) * S, 29 * S, (i * 10 + 8) * S], 2 * S, fill=c)
    save(im, "lamp.png")
    N = 64; strip = Image.new("RGBA", (340, 56 * N))
    for f in range(N):
        im, d = big(340, 56, (0, 0, 0, 0)); x = 22 + 296 * f / (N - 1)
        d.rounded_rectangle([4 * S, 22 * S, 336 * S, 34 * S], 6 * S, fill=(14, 15, 17)); d.rounded_rectangle([(x - 18) * S, 5 * S, (x + 18) * S, 51 * S], 5 * S, fill=(120, 125, 134), outline=(170, 175, 182), width=S); d.line([x * S, 9 * S, x * S, 47 * S], fill=INK, width=2 * S)
        strip.paste(im.resize((340, 56), Image.LANCZOS), (0, 56 * f))
    strip.save(OUT + "/slider.png", optimize=True)

    p = Page("play"); p.grid([(52, "CART"), (53, "SOUNDS"), (54, "PRESETS"), (55, "0"), (56, "1"), (57, "2"), (46, "3"), (47, "4"), (48, "5"), (49, "6"), (35, "7"), (34, "8"), (25, "9")], 20, 254, 88, 70, 8, 0, 13)
    p.text("PERFORMANCE", 20, 350, 16, "lm")
    p.grid([(36, "VOLUME"), (37, "PAN"), (38, "TIMBRE"), (39, "KEY ZONE"), (40, "TRANSPOSE"), (41, "RELEASE")], 20, 366, 132, 70, 8, 0, 6)
    p.grid([(26, "PATCH\nSELECT"), (27, "MIDI"), (28, "EFFECTS"), (29, "REPLACE\nPROGRAM"), (30, "MULTI A"), (31, "MULTI B")], 20, 462, 132, 70, 8, 0, 6)
    p.slider("DATA ENTRY", VALUE, 900, 372); p.grid([(63, "down"), (62, "up")], 900, 440, 166, 56, 8, 0, 2); p.slider("VOLUME", VOLUME, 900, 540)
    e = Page("edit"); e.text("MASTER", 20, 254, 16, "lm"); e.grid([(20, "MASTER"), (21, "STORAGE"), (24, "MIDI\nCONTROL")], 20, 270, 180, 70, 0, 16, 1)
    e.text("PROGRAMMING", 240, 254, 16, "lm")
    e.grid([(10, "LFO"), (12, "ENV 1"), (14, "ENV 2"), (16, "ENV 3"), (11, "PITCH"), (13, "PITCH\nMOD"), (15, "FILTERS"), (17, "OUTPUT"), (4, "WAVE"), (6, "MOD\nMIXER"), (2, "PROGRAM\nCONTROL"), (7, "EFFECTS"), (5, "SELECT\nVOICE"), (9, "COPY"), (3, "WRITE"), (8, "COMPARE")], 240, 270, 148, 70, 8, 16, 4)
    e.slider("DATA ENTRY", VALUE, 900, 282); e.grid([(63, "down"), (62, "up")], 900, 356, 166, 70, 8, 0, 2); e.slider("VOLUME", VOLUME, 900, 480)
    overlay = entry("overlay", "KnobOverlay", {"version": 1, "version ": 1, "actions": [{"version": 1, "onAction": "Focus Lost", "handler": "Focus Lost", "handleName": "Focus Lost", "additionalData": ""}], "overlayType": "Knob With Header", "scaleType": "Linear", "polarityType": "Unipolar", "showMinusSign": True, "handleName": "Data"}, "0 0 1280 800", focus="Yes")
    ring = {"version": 1, "backgroundColour": "00000000", "outlineColour": "ff5cffd6", "backgroundInset": 0.0, "outlineThickness": 2.0}
    slider = comp([entry("focus", "Focus", ring, B(0, 0, 340, 56), when="WhenFocussed"), entry("strip", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": "slider.png", "numFrames": N, "invert": False, "dragOrientation": "Horizontal", "handleName": "Data"}, B(0, 0, 340, 56))],
                  [act("Mouse Down", "Q-Link"), act("Double Click", "Show Overlay", "knob overlay"), act("Enter Pressed", "Show Overlay", "knob overlay")])
    tabs = [p.tab(0), e.tab(1)]
    tui = {"pageData": {"version": 1, "componentDefinitions": {"version": 2, "importFiles": [], "localComponentDefinitions": [{"key": "knob overlay", "value": comp([overlay], ignore=True)}, {"key": "slider", "value": slider}]},
                        "replacementStrings": [], "info": {"version": 1, "type": "CompleteDescription"}, "tabs": tabs}}
    txt = json.dumps(tui, indent=1); assert txt.count('"version ": 1') == 1    # the MPC wants "version" twice here (2, then 1), or the whole page stays black
    open(OUT + "/TUI.json", "w").write(re.sub(r'"version": 1,(\s*)"version ": 1', r'"version": 2,\1"version": 1', txt))
    off = {"Q-Link %d" % n: -1 for n in range(1, 17)}; q = dict(off, **{"Q-Link 13": VALUE, "Q-Link 14": VOLUME})
    json.dump({"version": 4, "info": {"version": 1, "type": "CompleteDescription"}, "Screen Mode Q-Links": {"version": 4, "map": [{"Tab": t, "SubTab": 1, "Bank Direction": "RowTopDown", "Q-Links": q} for t in (1, 2)]}, "Program Mode Q-Links": off}, open(OUT + "/Q-Links.json", "w"), indent=1)
    if "--preview" in sys.argv:
        msg = "INT2   AFRIQUE    BEBOP-BASS  FRENCHORN ".ljust(40) + "     IT MONSTAH    PASSION     PIANO-HI "
        for pg in (p, e):
            im = Image.open(OUT + "/" + pg.name + ".png").convert("RGB")
            for k in pg.kids[1:]:
                c = k["componentData"]; x, y, w, h = map(int, k["bounds"]["bounds"].split()); par = int(k["handle remapping"]["map"][0]["value"].split()[1]); f = 0
                if c["type"] == "Button": pic = Image.open(OUT + "/" + c["data"]["offImage"])
                elif c["type"] == "slider": pic = Image.open(OUT + "/slider.png"); f = 50
                else: pic = Image.open(OUT + "/" + c["data"]["image"]); f = (ord(msg[par - CELL]) - 32 + (64 if 7 <= par - CELL < 14 else 0)) if CELL <= par < LAMP else int(par == LAMP + 7)
                pic = pic.convert("RGBA").crop((0, f * h, w, f * h + h)); im.paste(pic, (x, y), pic)
            im.save(ROOT + "/build/preview-%s.png" % pg.name)
main()
