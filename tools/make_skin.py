#!/usr/bin/env python3
"""The plain working screen: skins/TUI.json, Q-Links.json and pictures; --preview writes build/preview-*.png. Parameter numbers: src/VfxPlugin.cpp."""
import json, os, re, shutil, sys
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import params as E
from math import cos, sin, radians
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = ROOT + "/skins"
VALUE, VOLUME, BUTTON, CELL, LAMP = 0, 1, 2, 66, 146
W, H, S = 1280, 628, 3
BODY, KEY, EDGE, INK, GLASS, VFD, RED = (27, 28, 29), (50, 52, 55), (62, 66, 70), (222, 222, 220), (5, 9, 10), (92, 255, 214), (255, 62, 48)
PLATE, CYAN, ON, BRAND = (36, 37, 38), (92, 184, 196), (88, 94, 100), (33, 35, 44)    # the look follows the SoniqVX skin
CW, CH, X0, ROWS = 30, 46, 40, (70, 122)
SOFT = [(58, 90, 8), (42, 490, 8), (43, 890, 8), (50, 90, 184), (44, 490, 184), (45, 890, 184)]    # button, x, y
LAMP_OF = {52: 15, 53: 13, 54: 7, 55: 14, 56: 6, 57: 4, 46: 12, 47: 3, 48: 11, 49: 2, 35: 10, 34: 1, 25: 9, 8: 5, 30: 0, 31: 8}
ARROWS = {"up": 1, "down": -1}
def font(px): return ImageFont.truetype(ROOT + "/tools/fonts/TitilliumWeb-SemiBold.ttf", int(px * S))
def B(x, y, w, h): return "%d %d %d %d" % (x, y, w, h)
def big(w, h, c): im = Image.new("RGBA", (w * S, h * S), c); return im, ImageDraw.Draw(im)
def save(im, name): im.resize((im.width // S, im.height // S), Image.LANCZOS).save(OUT + "/" + name, optimize=True); return name

def nice(t): return " ".join(w if w in ("LFO", "HF", "LF", "FX1", "FX2") else w.capitalize() for w in t.split(" "))
def slant(im, cx, cy, t, px, c=INK):
    """a slanted label, centred on cx, cy (im is drawn at S times)"""
    f = font(px); l, top, r, b = f.getbbox(t); w, h = r + px * S, b + 6 * S
    g = Image.new("L", (w, h), 0); ImageDraw.Draw(g).text((px * S // 4, 0), t, font=f, fill=255)
    g = g.transform((w, h), Image.AFFINE, (1, .2, -.12 * h, 0, 1, 0), Image.BICUBIC)
    im.paste(Image.new("RGBA", (w, h), c + (255,)), (int(cx * S - w // 2), int(cy * S - (top + b) / 2)), g)
def segments():
    t = open(ROOT + "/docs/mame-ref/esqvfd.cpp").read(); v = [int(x, 16) for x in re.findall(r"^\t0x([0-9a-f]{4}),", t, re.M)[:64]]
    assert len(v) == 64, len(v); extra = {"!": 1 << 3 | 1 << 12, "%": 0x90 | 1, "&": 0xc227 & ~2 | 1 << 11, ",": 1 << 4, ":": 1 << 12 | 1 << 3, ";": 1 << 4 | 1 << 3, "?": 1 << 2 | 1 << 1 | 1 << 14 | 1 << 10}
    for c, b in extra.items():
        if not v[ord(c) - 32]: v[ord(c) - 32] = b
    return v
def cells(name="vfd", w=CW, h=CH):
    """128 frames: 64 characters, plain then underlined, drawn from the display's own segments"""
    L, R, T, M, D, C = 6, 24, 6, 20, 34, 15
    seg = {0: (L, T, L, M), 1: (R, T, R, M), 2: (L, T, R, T), 3: (C, T, C, M), 4: (C, M, L, D), 5: (R, M, R, D), 6: (L, T, C, M), 7: (R, T, C, M),
           9: (L, D, R, D), 10: (C, M, C, D), 11: (C, M, R, D), 13: (L, M, L, D), 14: (C, M, R, M), 15: (L, M, C, M)}
    strip = Image.new("RGB", (w, 128 * h), GLASS)
    for f in range(128):
        im, d = big(CW, CH, GLASS + (255,)); bits = segments()[f % 64]
        for b, (x0, y0, x1, y1) in seg.items():
            if bits >> b & 1:
                dx, dy = (x1 > x0) - (x1 < x0), (y1 > y0) - (y1 < y0); k = 1.3
                sl = lambda x, y: (x + (M - y) * .12) * S
                d.line([sl(x0 + dx * k, y0 + dy * k), (y0 + dy * k) * S, sl(x1 - dx * k, y1 - dy * k), (y1 - dy * k) * S], fill=VFD, width=int(2.6 * S))
        if bits >> 12 & 1: d.ellipse([25 * S, 33 * S, 28 * S, 36 * S], fill=VFD)
        if f >= 64: d.rectangle([3 * S, 40 * S, 27 * S, 42.5 * S], fill=VFD)
        strip.paste(im.convert("RGB").resize((w, h), Image.LANCZOS), (0, f * h))
    strip.save(OUT + "/" + name + ".png", optimize=True)

def entry(name, typ, data, b, param=None, focus="No", when="Always", ind=None):
    return {"version": 2, "componentData": {"version": 1, "name": name, "type": typ, "data": data},
            "handle remapping": {"version": 1, "map": [] if param is None else [{"key": "Data", "value": "Parameter %d" % param}]},
            "bounds": {"version": 1, "acceptsHWFocus": focus, "showWhenDataModelInvalid": "Show", "whenVisible": when, "boundsType": "Absolute", "bounds": b, **({"version": 2, "additionalInvalidatingHandles": ind} if ind else {})}}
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
    def tab(s, i, sub=0):
        save(s.im, s.name + ".png")
        for a in range(len(s.taps)):
            for b in range(a):
                (x, y, w, h), (u, v, q, r) = s.taps[a], s.taps[b]; assert x >= u + q or u >= x + w or y >= v + r or v >= y + h, ("overlap", s.name, s.taps[a], s.taps[b])
        for x, y, w, h in s.taps: assert x >= 0 and y >= 0 and x + w <= W and y + h <= H, ("off the page", x, y, w, h)
        return {"version": 1, "tabName": "PANEL", "fnKeyIndex": i, "fnKeySubIndex": sub, "componentDefinition": comp(s.kids, bg="ff26282c"), "qlinkBoundsData": []}

VFDHEX, CLEAR = "ff5cffd6", (0, 0, 0, 3)    # alpha 3: invisible, but still a place to tap
KW, KH, FRAMES = 100, 112, 65
def indexed(k, name, n): return "IndexedEnabling/%d/%d/Parameter %d" % (k, n, E.P(name))
def ranged(a, b, name, n):
    if a == b: return indexed(a, name, n)    # the MPC never shows a control whose range is one value
    return "RangedEnabling/%d/%d/%d/Parameter %d" % (a, b, n, E.P(name))
def value_label(b, h=17.0, just="horizontallyCentred verticallyCentred"):
    return entry("value", "Label", {"version": 1, "textStyle": {"version": 1, "font": {"version": 1, "name": "Titillium", "style": "SemiBold", "height": h * 1.35}, "colour": VFDHEX, "justification": just, "case": "Original"}, "type": "Value", "handleName": "Data"}, b)
def knob_strip(name, bi):
    strip = Image.new("RGBA", (84, 84 * FRAMES))
    for f in range(FRAMES):
        im, d = big(84, 84, (0, 0, 0, 0)); c, R, a = 42, 30, 135 + 270 * f / (FRAMES - 1); m = 270 if bi else 135
        ring = [(c - R - 8) * S, (c - R - 8) * S, (c + R + 8) * S, (c + R + 8) * S]; d.arc(ring, 135, 405, fill=(58, 62, 68), width=4 * S)
        if abs(a - m) > 2.5: d.arc(ring, min(a, m), max(a, m), fill=CYAN, width=4 * S)
        d.ellipse([(c - R) * S, (c - R + 3) * S, (c + R) * S, (c + R + 3) * S], fill=(14, 15, 16))
        for i in range(R): g = 78 - i if i < 3 else 52 + i // 3; d.ellipse([(c - R + i) * S, (c - R + i) * S, (c + R - i) * S, (c + R - i) * S], fill=(g, g, g + 3))
        t = radians(a); d.line([(c + 12 * cos(t)) * S, (c + 12 * sin(t)) * S, (c + 27 * cos(t)) * S, (c + 27 * sin(t)) * S], fill=INK, width=4 * S)
        strip.paste(im.resize((84, 84), Image.LANCZOS), (0, 84 * f))
    strip.save(OUT + "/" + name + ".png", optimize=True)
MADE = {}
def art(name, w, h, draw):
    if name not in MADE: MADE[name] = 1; im, d = big(w, h, (0, 0, 0, 0)); draw(im, d); save(im, name)
    return name
def slugged(t): return re.sub(r"\W+", "_", t.replace("+", "p").replace("*", "s").replace(".", "d")).strip("_").lower() or "blank"
def box_key(d, w, h, on, label, px, lamp=False):
    d.rectangle([S, S, w * S - S, h * S - S], fill=ON if on else KEY)
    if on and not lamp: d.rectangle([8 * S, 3 * S, (w - 8) * S, 6 * S], fill=CYAN)
    f = font(px)
    while f.getlength(label) > (w - 8) * S: px -= .5; f = font(px)
    d.text((w * S / 2, (h / 2 + (7 if lamp else 1)) * S), label, font=f, fill=INK, anchor="mm")

class Edit:
    """One editor page. Coordinates are the page's own (the MPC's bar above it is not counted)."""
    def __init__(s, name, title, top=10, dy=8):
        s.name, s.title, s.groups, s.q, s.lists, s.taps, s.panels = name, title, [], [], [], [], []
        s.base, s.bd = big(W, H, BODY + (255,)); s.kids = [entry("panel", "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": name + ".png"}, B(0, 0, W, H))]
        s.im, s.d = s.base, s.bd; s.header(top)
        s.fixed, s.ftaps, s.dy = len(s.kids), len(s.taps), dy
        s.im, s.d = big(W, H, (0, 0, 0, 0))    # the page's own drawing, laid over the panels
    def header(s, y):
        """the sound and voice on the display's own letters, then the six voices with their wave names"""
        s.d.rectangle([10 * S, y * S, 510 * S, (y + 80) * S], fill=GLASS, outline=EDGE, width=S)
        s.cells(E.T_SOUND, 16, 24, y + 6); s.cells(E.T_VOICE, 12, 24, y + 42)
        def face(im, d, on):
            d.rectangle([0, 0, 120 * S - 1, 80 * S - 1], fill=ON if on else KEY); d.rectangle([8 * S, 3 * S, 112 * S, 6 * S], fill=CYAN)
            d.rectangle([6 * S, 40 * S, 114 * S, 72 * S], fill=CLEAR)
        def lamp(im, d):
            for i, c in enumerate(((78, 28, 26), RED)): d.ellipse([S, (i * 16 + 1) * S, 15 * S, (i * 16 + 15) * S], fill=c)
        for i in range(6):
            x = 518 + i * 126; s.d.rectangle([(x + 6) * S, (y + 40) * S, (x + 114) * S, (y + 72) * S], fill=GLASS)
            v = value_label(B(x + 7, y + 40, 106, 32), 13); v["handle remapping"]["map"] = [{"key": "Data", "value": "Parameter %d" % E.P("vw%d" % i)}]; s.add(v)
            pics = [art("voice%d_%d.png" % (i, on), 120, 80, lambda im, d: (face(im, d, on), slant(im, 44, 22, "Voice %d" % (i + 1), 17))) for on in (0, 1)]
            s.button("voice", pics[1], pics[0], x, y, 120, 80, i, 6)
            s.add(entry("von%d" % (i + 1), "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": art("vlamp.png", 16, 32, lamp), "numFrames": 2, "handleName": "Data"}, B(x + 96, y + 14, 16, 16), E.P("von%d" % (i + 1))))
    def text(s, t, x, y, px, a="mm", c=INK): s.d.text((x * S, y * S), t, font=font(px), fill=c, anchor=a)
    def add(s, e, tap=None, ind=None):
        s.kids.append(e)
        if tap: s.taps.append(tap + (tuple(ind or ()),))
    def cells(s, at, n, x, y):
        for i in range(n): s.add(entry("text %d" % (at + i), "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": "vfds.png", "numFrames": 128, "handleName": "Data"}, B(x + i * 21, y, 21, 32), E.TEXT + at + i))
    def button(s, par, on, off, x, y, w, h, k=1, n=1, ind=None): s.add(entry("%s %d" % (par, k), "Button", {"version": 2, "onImage": on, "offImage": off, "buttonId": k, "numButtonsInGroup": n, "handleName": "Data", "gestureBehaviour": "Instant"}, B(x, y, w, h), E.P(par), ind=ind), (x, y, w, h), ind)
    def key(s, par, label, x, y, w, h, k=1, n=1, px=16, lamp=None, ind=None):
        pics = [art("e_%s_%dx%d_%d%s.png" % (slugged(label), w, h, on, "l" if lamp else ""), w, h, lambda im, d: box_key(d, w, h, on, label, px, lamp)) for on in (0, 1)]
        s.button(par, pics[1], pics[0], x, y, w, h, k, n, ind)
        if lamp: s.add(entry(lamp, "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": "lamp.png", "numFrames": 2, "handleName": "Data"}, B(x + w // 2 - 15, y + 4, 30, 10), E.P(lamp)))
    def keys(s, par, labels, x, y, w, h, cols=1, gx=6, gy=8, ind=None, px=15):
        for i, l in enumerate(labels): s.key(par, l, x + i % cols * (w + gx), y + i // cols * (h + gy), w, h, i, len(labels), px, ind=ind)
    def box(s, title, x, y, w, h, q=None):
        if s.dy: y, h = (96, 252) if y < 300 else (352, 272)    # the two rows of a page with the header above
        s.panels.append((nice(title), x, y, w, h))
        if q: s.groups.append(B(x, y, w, h)); s.q.append(q)
    def caption(s, t, cx, y, ind=None):
        t = nice(t)
        if not ind: return slant(s.im, cx, y, t, 15)
        s.add(entry("caption", "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": art("c_%s.png" % slugged(t), 130, 20, lambda im, d: slant(im, 65, 10, t, 15))}, B(cx - 65, y - 10, 130, 20), ind=ind))
    def knob(s, par, label, cx, cy, ind=None, strip=None):
        e = next((e for e in E.VOICE + E.GLOBAL if e[0] == par), None); bi = bool(e) and e[2] < 0
        if strip: s.add(entry("caption", "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": strip, "numFrames": 22, "handleName": "Data"}, B(cx - 65, cy - 60, 130, 20), E.P("fxtype")))
        else: s.caption(label, cx, cy - 50, ind)
        s.add(entry(par, "knob bi" if bi else "knob", {"version": 1, "handleName": "Data"}, B(cx - KW // 2, cy - 42, KW, KH), VOLUME if par == "volume" else E.P(par), "Yes", ind=ind), (cx - KW // 2, cy - 42, KW, KH), ind)
    def well(s, x, y, w): s.d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + 38) * S], 3 * S, fill=GLASS, outline=(16, 17, 19), width=2 * S)
    def field(s, par, label, x, y, w, ind=None, h=38, fh=17.0):
        """live text in a window; a tap opens its list"""
        if ind: s.add(entry("window", "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": art("well_%d.png" % w, w, 38, lambda im, d: d.rounded_rectangle([0, 0, w * S - 1, 38 * S - 1], 3 * S, fill=GLASS, outline=(16, 17, 19), width=2 * S))}, B(x, y, w, 38), ind=ind))
        elif h == 38: s.well(x, y, w)
        s.caption(label, x + w // 2, y - 11, ind)
        if par != "wave": e = value_label(B(x + 2, y, w - 4, h), fh); e["handle remapping"]["map"] = [{"key": "Data", "value": "Parameter %d" % E.P(par)}]; e["bounds"] = entry("", "", {}, B(x + 2, y, w - 4, h), ind=ind)["bounds"]; s.add(e)
        blank = art("blank_%dx%d.png" % (w, h), w, h, lambda im, d: d.rectangle([0, 0, w * S, h * S], fill=CLEAR)); s.lists.append(par)
        s.button("open", blank, blank, x, y, w, h, E.LISTS.index(par) + 1, len(E.LISTS) + 1, ind)
    def graph(s, n, X, Y, Q, R):
        k = "e%d" % n
        s.d.rounded_rectangle([X * S, Y * S, (X + Q) * S, (Y + R) * S], 3 * S, fill=GLASS, outline=(16, 17, 19), width=2 * S)
        for i in range(1, 5): s.d.line([(X + Q * i / 5) * S, (Y + 6) * S, (X + Q * i / 5) * S, (Y + R - 6) * S], fill=(20, 44, 42), width=S)
        d = {"version": 1, "envelopeType": "Pitch", "envelopeStyle": "WithoutHeader", "envelopeName": "envelope %d" % n, "backgroundColour": "00000000", "scaleColour": "00000000", "lineColour": VFDHEX, "fillColour": "00000000", "highlightColour": "2a5cffd6", "lineWidth": 3,
             "handleWidth": 28, "handleHeight": 28, "handleShape": "Circle", "handleLineWidth": 3, "handleLineColour": VFDHEX, "handleFillColour": "ff060e10", "handleTextColour": "00000000", "handleLineWidthOnPressed": 3, "handleLineColourOnPressed": VFDHEX, "handleFillColourOnPressed": VFDHEX,
             "handleTextColourOnPressed": "00000000", "handleArrowLineColourOnPressed": VFDHEX, "handleArrowFillColourOnPressed": "ff060e10"}
        for a, b in zip(("Level1", "Delay", "Level2", "Attack", "Level3", "Decay", "Sustain", "Release", "Level5"), ("l0", "t0", "l1", "t1", "l2", "t2", "l3", "t3", "l4")): d["pitchEnvelope%sHandle" % a] = "Parameter %d" % E.P(k + b)
        d.update({"forceHideShapeHandles": True, "forceCurveShape": 0.5, "curveType": "Quadratic"}); s.add(entry("env %d" % n, "Envelope", d, B(X + 17, Y + 17, Q - 34, R - 34), focus="Yes"), (X, Y, Q, R))
    def env(s, n, x, y, w, h):
        k = "e%d" % n; s.box("Envelope %d" % n, x, y, w, h, [k + "t0", k + "l1", k + "t3", k + "rel"]); X, Y, Q, R = x + 14, y + 22, w - 130, h - 34
        s.graph(n, X, Y, Q, R); s.knob(k + "rel", "Release", x + w - 58, y + 130)
    def envfull(s, n, x, title):
        """all of one envelope: its graph and every value"""
        k = "e%d" % n; s.box(title, x, 96, 412, 528); s.groups.append(B(x, 96, 412, 528)); s.q.append([k + "t0", k + "l1", k + "t3", k + "rel"])
        s.graph(n, x + 10, 134, 392, 188)
        rows = [(("l0", "Initial"), ("l1", "Peak"), ("l2", "Break 1"), ("l3", "Break 2"), ("l4", "Sustain")), (("t0", "Attack"), ("t1", "Decay 1"), ("t2", "Decay 2"), ("t3", "Decay 3"), ("rel", "Release")),
                (("kbd", "Kbd Trk"), ("vlev", "Vel Lvl"), ("vatk", "Vel Atk"), ("curve", "Curve"), ("mode", "Mode"))]
        for r, row in enumerate(rows):
            for c, (a, b) in enumerate(row):
                bx, by = x + 9 + c * 79 + 2, 352 + r * 90; s.d.rectangle([bx * S, by * S, (bx + 74) * S, (by + 56) * S], fill=GLASS, outline=EDGE, width=S)
                if a in ("curve", "mode"): s.field(k + a, b, bx, by, 74, h=56, fh=12.0)
                else: s.caption(b, bx + 37, by - 12); s.add(entry(k + a, "cell", {"version": 1, "handleName": "Data"}, B(bx, by, 74, 56), E.P(k + a), "Yes"), (bx, by, 74, 56))
    def response(s, n, x, y, w, h, wide=False):
        k = "e%d" % n; s.box("Envelope %d Response" % n, x, y, w, h, [k + "vlev", k + "vatk", k + "kbd"])
        for i, (a, b) in enumerate((("vlev", "VEL LEVEL"), ("vatk", "VEL ATTACK"), ("kbd", "KEYBOARD"))): s.knob(k + a, b, x + 64 + i * (118 if not wide else 130), y + (78 if not wide else 120))
        if wide: s.field(k + "mode", "MODE", x + 420, y + 66, 176); s.field(k + "curve", "VEL CURVE", x + 420, y + 156, 176)
        else: s.field(k + "mode", "MODE", x + 20, y + 200, 156); s.field(k + "curve", "VEL CURVE", x + 190, y + 200, 156)
    def popups(s):
        for par in s.lists:
            n, opt = E.LISTS.index(par) + 1, E.options(par); ind = [indexed(n, "open", len(E.LISTS) + 1)]; rows, cw, ch = (16, 174, 34) if par == "wave" else (min(8, len(opt)) if len(opt) <= 16 else 11, 220, 46)
            cols = (len(opt) + rows - 1) // rows; w, h = cols * cw + 20, rows * ch + 58; x, y = (W - w) // 2, (H - h) // 2; name = "list_%s.png" % par
            def panel(im, d):
                d.rounded_rectangle([0, 0, w * S - 1, h * S - 1], 8 * S, fill=(30, 32, 36, 255), outline=VFD, width=2 * S); t = next(e[1] for e in E.VOICE + E.GLOBAL if e[0] == par).upper(); d.text((18 * S, 25 * S), t, font=font(18), fill=VFD, anchor="lm")
                for i, o in enumerate(opt):
                    a, b = 10 + i // rows * cw, 48 + i % rows * ch; tint = par == "wave" and sum(i >= c for c in E.CLASS_FIRST) % 2; d.rounded_rectangle([(a + 2) * S, (b + 2) * S, (a + cw - 2) * S, (b + ch - 2) * S], 3 * S, fill=(16, 34, 34, 255) if tint else GLASS); d.text(((a + cw / 2) * S, (b + ch / 2) * S), o, font=font(16), fill=INK, anchor="mm")
            shade = art("shade.png", W, H, lambda im, d: d.rectangle([0, 0, W * S, H * S], fill=(0, 0, 0, 150)))
            s.button("open", shade, shade, 0, 0, W, H, 0, len(E.LISTS) + 1, ind)
            s.kids.append(entry("list", "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": art(name, w, h, panel)}, B(x, y, w, h), ind=ind))
            hit = [art("hit_%dx%d_%d.png" % (cw, ch, on), cw, ch, lambda im, d: d.rounded_rectangle([3 * S, 3 * S, (cw - 3) * S, (ch - 3) * S], 3 * S, fill=CLEAR, outline=VFD if on else CLEAR, width=2 * S)) for on in (0, 1)]
            for i in range(len(opt)): s.button(par, hit[1], hit[0], x + 10 + i // rows * cw, y + 48 + i % rows * ch, cw, ch, i, len(opt), ind)
            s.key("open", "X", x + w - 62, y + 6, 52, 38, 0, len(E.LISTS) + 1, ind=ind)
    def keyboard(s):
        """names a favourite: the whole page, shown while kb_open is on"""
        ind = [indexed(1, "kb_open", 2)]
        def panel(im, d):
            d.rectangle([0, 0, W * S, H * S], fill=(30, 32, 36, 255)); d.rounded_rectangle([420 * S, 22 * S, 860 * S, 92 * S], 4 * S, fill=GLASS, outline=(14, 15, 17), width=3 * S); d.text((400 * S, 57 * S), "FAVOURITE NAME", font=font(20), fill=VFD, anchor="rm")
        s.kids.append(entry("keyboard", "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": art("keyboard.png", W, H, panel)}, B(0, 0, W, H), ind=ind))
        blank = art("blank_page.png", W, H, lambda im, d: d.rectangle([0, 0, W * S, H * S], fill=CLEAR)); s.button("kb_open", blank, blank, 0, 0, W, H, 1, 2, ind)    # a tap between the keys stays here
        for i in range(11): s.kids.append(entry("name %d" % i, "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": "vfd.png", "numFrames": 128, "handleName": "Data"}, B(475 + i * CW, 34, CW, CH), E.KBNAME + i, ind=ind))
        k = lambda n: "key_%d" % E.KEYCAPS.index(n)
        for r, row in enumerate(("1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM")):
            for i, c in enumerate(row): s.key(k(c), c, 64 + r * 30 + i * 106, 112 + r * 92, 98, 84, px=26, ind=ind)
        s.key(k("DELETE"), "DELETE", 1124, 112, 120, 84, ind=ind); s.key(k("SPACE"), "SPACE", 896, 388, 348, 84, ind=ind)
        s.key("kb_open", "CANCEL", 64, 500, 260, 96, 0, 2, px=20, ind=ind); s.key(k("SAVE"), "SAVE", 984, 500, 260, 96, px=20, ind=ind)
    def compose(s):
        """panels, then the page's own layer and controls, moved down under the header"""
        d = s.bd
        for title, x, y, w, h in s.panels:
            d.rectangle([x * S, y * S, (x + w) * S, (y + h) * S], fill=PLATE)
            if title: d.text(((x + (40 if B(x, y, w, h) in s.groups else 14)) * S, (y + 14) * S), title, font=font(18), fill=INK, anchor="lm"); d.rectangle([(x + 14) * S, (y + 25) * S, (x + w - 14) * S, (y + 28) * S], fill=CYAN)
        under = [(x, y) for _, x, y, w, h in s.panels]; layer = Image.new("RGBA", s.base.size); layer.paste(s.im, (0, s.dy * S)); s.base.alpha_composite(layer)
        for k in s.kids[s.fixed:]:
            x, y, w, h = map(int, k["bounds"]["bounds"].split()); k["bounds"]["bounds"] = B(x, y + s.dy, w, h)
        s.taps[s.ftaps:] = [(x, y + s.dy, w, h, i) for x, y, w, h, i in s.taps[s.ftaps:]]
    def tab(s, i, sub=0):
        s.compose(); save(s.base, s.name + ".png"); t = s.taps
        for a in range(len(t)):
            for b in range(a):
                (x, y, w, h, i1), (u, v, q, r_, i2) = t[a], t[b]
                assert i1 != i2 or x >= u + q or u >= x + w or y >= v + r_ or v >= y + h, ("overlap", s.name, t[a], t[b])
        for x, y, w, h, _ in t: assert x >= 0 and y >= 0 and x + w <= W and y + h <= H, ("off the page", s.name, x, y, w, h)
        s.popups(); s.name == "e_play" and s.keyboard(); return {"version": 1, "tabName": s.title, "fnKeyIndex": i, "fnKeySubIndex": sub, "componentDefinition": comp(s.kids, bg="ff26282c"), "qlinkBoundsData": s.groups}

def editor():
    p = Edit("e_play", "PLAY", top=70, dy=0)
    p.d.rectangle([0, 0, W * S, 62 * S], fill=BRAND); p.d.rectangle([0, 59 * S, W * S, 62 * S], fill=CYAN)
    for f, h, x, y in (("soniqvx_logo.png", 50, 24, 5), ("sd88me_row.png", 38, None, 10)):
        a = Image.open(ROOT + "/tools/art/" + f).convert("RGBA"); a = a.resize((a.width * h * S // a.height, h * S), Image.LANCZOS); p.im.alpha_composite(a, (x * S if x is not None else 1256 * S - a.width, y * S))
    p.box("Sounds", 10, 158, 810, 224)
    for i in range(6):
        x, y = 24 + i % 3 * 264, 196 + i // 3 * 88; p.d.rectangle([x * S, y * S, (x + 254) * S, (y + 82) * S], fill=GLASS, outline=EDGE, width=S); p.cells(E.T_TILES + 11 * i, 11, x + 11, y + 25)
        pics = [art("tile_%d.png" % on, 254, 82, lambda im, d: d.rectangle([S, S, 253 * S, 81 * S], fill=CLEAR, outline=CYAN if on else CLEAR, width=3 * S)) for on in (0, 1)]; p.button("tile", pics[1], pics[0], x, y, 254, 82, i, 7)
    p.box("Bank", 828, 158, 442, 224); p.keys("bank", [str(i) for i in range(10)], 842, 196, 78, 50, 5, 6, 6, px=18); p.key("prev", "PREVIOUS", 842, 316, 204, 54); p.key("next", "NEXT", 1052, 316, 204, 54)
    p.box("Performance", 10, 390, 626, 162, ["volume", "timbre", "release", "gtime"])
    for i, (a, b) in enumerate((("volume", "Volume"), ("timbre", "Timbre"), ("release", "Release"), ("gtime", "Glide Time"))): p.knob(a, b, 90 + i * 155, 481)
    p.box("Patch Select", 644, 390, 310, 162); p.keys("patch", ["0 0", "0 *", "* 0", "* *"], 658, 434, 66, 104, 4, 6, 8, px=20)
    p.box("Favourite", 962, 390, 308, 162); p.d.rectangle([976 * S, 430 * S, 1256 * S, 470 * S], fill=GLASS, outline=EDGE, width=S); v = value_label(B(980, 431, 272, 38)); v["handle remapping"]["map"] = [{"key": "Data", "value": "Parameter %d" % E.P("favnow")}]; p.add(v)
    p.key("fav_add", "+FAV", 976, 478, 136, 60); p.key("fav_del", "-FAV", 1120, 478, 136, 60)
    p.box("", 10, 556, 1260, 70)
    for i, (a, b) in enumerate((("bend", "Bend Range"), ("dmult", "Delay Mult"), (None, None), ("ptsw", "Pitch Table"), ("fxtype", "Effect"))):
        if a: p.field(a, b, 28 + i * 252, 582, 216)
    p.caption("Restrike", 640, 571); p.well(532, 582, 216); p.add(entry("restrike", "number", {"version": 1, "handleName": "Data"}, B(532, 582, 216, 38), E.P("restrike"), "Yes"), (532, 582, 216, 38))
    en = Edit("e_env", "ENV", dy=0)
    for n, title in enumerate(("Envelope 1  -  Pitch", "Envelope 2  -  Filter", "Envelope 3  -  Volume")): en.envfull(n + 1, 10 + n * 424, title)
    w = Edit("e_wave", "WAVE"); n = 10; w.box("WAVE", 20, 102, 860, 226, ["wstart", "wvel", "wdelay"]); w.field("wclass", "CLASS", 36, 144, 220); w.well(272, 144, 592); w.cells(E.T_WAVE, 9, 474, 147); w.field("wave", "WAVE", 272, 144, 592)
    normal, multi = [ranged(0, 6, "wclass", n)], [indexed(9, "wclass", n)]
    w.knob("wstart", "START", 340, 254, normal); w.knob("mstart", "LOOP START", 340, 254, multi); w.knob("wvel", "", 464, 254, normal); w.caption("VEL MOD", 464, 204, [ranged(0, 5, "wclass", n)]); w.caption("MOD AMT", 464, 204, [indexed(6, "wclass", n)]); w.knob("mlen", "LENGTH", 464, 254, multi); w.knob("wdelay", "DELAY", 588, 254)
    w.field("tsrc", "MOD SOURCE", 36, 246, 220, [indexed(6, "wclass", n)]); w.keys("wdir", ["FORWARD", "REVERSE"], 672, 232, 92, 52, 2, 6, ind=[ranged(0, 5, "wclass", n)]); w.keys("mdir", ["FORWARD", "REVERSE"], 672, 232, 92, 52, 2, 6, ind=multi)
    w.box("PITCH", 896, 102, 364, 226, ["oct", "semi", "fine"]); [w.knob(a, b, 960 + i * 118, 176) for i, (a, b) in enumerate((("oct", "OCTAVE"), ("semi", "SEMITONE"), ("fine", "FINE")))]; w.caption("Pitch Table", 1078, 267); w.keys("ptable", ["SYSTEM", "ALL C4"], 916, 278, 159, 38, 2, 6)
    w.box("PITCH MOD", 20, 354, 440, 260, ["penv", "plfo", "pamt"]); [w.knob(a, b, 98 + i * 142, 432) for i, (a, b) in enumerate((("penv", "ENV 1"), ("plfo", "LFO"), ("pamt", "MOD AMT")))]; w.field("psrc", "MOD SOURCE", 40, 554, 190); w.field("glide", "GLIDE", 246, 554, 194); w.env(1, 476, 354, 784, 260)
    f = Edit("e_filter", "FILTER"); f.box("FILTER 1", 20, 102, 612, 226, ["f1cut", "f1kbd", "f1env", "f1amt"]); f.keys("f1poles", ["LOW PASS / 2", "LOW PASS / 3"], 36, 122, 140, 46); f.field("f1src", "MOD SOURCE", 36, 264, 140)
    f.box("FILTER 2", 648, 102, 612, 226, ["f2cut", "f2kbd", "f2env", "f2amt"]); f.keys("f2pass", ["HIGH PASS", "LOW PASS"], 664, 122, 140, 46); f.field("f2src", "MOD SOURCE", 664, 264, 140)
    for i, (a, b) in enumerate((("cut", "CUTOFF"), ("kbd", "KEYBOARD"), ("env", "ENV 2"), ("amt", "MOD AMT"))): f.knob("f1" + a, b, 246 + i * 107, 220); f.knob("f2" + a, b, 874 + i * 107, 220)
    f.env(2, 20, 354, 860, 260); f.response(2, 896, 354, 364, 260)
    o = Edit("e_output", "OUTPUT"); o.box("VOLUME", 20, 102, 612, 226, ["vol", "vamt", "kscale", "vthr"]); o.caption("THIS VOICE", 106, 124); o.keys("vstat", ["OFF", "ON"], 36, 138, 67, 50, 2, 6); o.field("vsrc", "MOD SOURCE", 36, 264, 140)
    o.box("PAN / KEYS", 648, 102, 612, 226, ["pan", "panamt", "klo", "khi"]); o.caption("Output", 734, 135); o.keys("dest", ["DRY", "FX1", "FX2"], 664, 146, 44, 40, 3, 4); o.field("pansrc", "PAN SOURCE", 664, 264, 140)
    for i, (a, b, c, d) in enumerate((("vol", "VOLUME", "pan", "PAN"), ("vamt", "MOD AMT", "panamt", "MOD AMT"), ("kscale", "KEY SCALE", "klo", "LOW KEY"), ("vthr", "VEL THRESH", "khi", "HIGH KEY"))): o.knob(a, b, 246 + i * 107, 220); o.knob(c, d, 874 + i * 107, 220)
    o.env(3, 20, 354, 700, 260); o.response(3, 736, 354, 364, 260); o.box("VOICE", 1116, 354, 144, 260); o.field("prio", "PRIORITY", 1128, 398, 120); o.caption("PRE-GAIN", 1188, 488); o.keys("gain", ["OFF", "ON"], 1128, 502, 57, 50, 2, 6)
    m = Edit("e_mod", "MOD"); m.box("LFO", 20, 102, 1240, 226, ["lrate", "lramt", "ldepth", "ldelay"]); [m.knob(a, b, 104 + i * 140, 220) for i, (a, b) in enumerate((("lrate", "RATE"), ("lramt", "RATE MOD"), ("ldepth", "DEPTH"), ("ldelay", "DELAY")))]
    m.field("lrsrc", "RATE SOURCE", 640, 154, 280); m.field("ldsrc", "DEPTH SOURCE", 640, 252, 280); m.caption("Shape", 1090, 143); m.keys("lshape", ["TRI", "SINE", "S/T", "P.SIN", "P.TRI", "SAW", "SQR"], 950, 154, 65, 32, 4, 6, 6, px=14); m.caption("RESTART", 1090, 241); m.keys("lreset", ["OFF", "ON"], 950, 252, 137, 50, 2, 6)
    m.response(1, 20, 354, 612, 260, True); m.box("MIXER / NOISE", 648, 354, 612, 260, ["noise"]); m.field("mix1", "SOURCE 1", 668, 420, 220); m.field("mix2", "SOURCE 2", 668, 510, 220); m.field("mscale", "SOURCE 2 SCALE", 906, 420, 180); m.field("mshape", "SHAPE", 906, 510, 180); m.knob("noise", "NOISE RATE", 1178, 474)
    x = Edit("e_effects", "EFFECTS"); x.box("EFFECT", 20, 102, 612, 226, ["fx1", "fx2"]); x.field("fxtype", "TYPE", 40, 200, 300); x.knob("fx1", "FX1 MIX", 430, 220); x.knob("fx2", "FX2 MIX", 554, 220)
    for i in range(E.SLOTS):
        st = big(130, 20 * 22, (0, 0, 0, 0))
        for t, pg in enumerate(E.FX):
            if i < len(pg): slant(st[0], 65, t * 20 + 10, nice(pg[i][0]), 15)
        save(st[0], "fxcap_%d.png" % i); g = i // 4
        x.knob("k_%d" % i, "", (724 if g != 1 else 96) + i % 4 * 142, (220 if g == 0 else 480), [ranged(i + 1, E.SLOTS, "fxcount", E.SLOTS + 1)], "fxcap_%d.png" % i)
    x.box("MAIN", 648, 102, 612, 226, ["k_0", "k_1", "k_2", "k_3"]); x.box("DETAIL", 20, 354, 612, 260, ["k_4", "k_5", "k_6", "k_7"]); x.box("EXTRA", 648, 354, 612, 260, ["k_8", "k_9"])
    return [p, w, en, f, o, m, x]

def main():
    if os.path.isdir(OUT): shutil.rmtree(OUT)
    os.makedirs(OUT); cells(); cells("vfds", 21, 32); knob_strip("knob", False); knob_strip("knobbi", True)
    im, d = big(30, 20, (0, 0, 0, 0))
    for i, c in enumerate(((74, 26, 24), RED)): d.rounded_rectangle([S, (i * 10 + 1) * S, 29 * S, (i * 10 + 8) * S], 2 * S, fill=c)
    save(im, "lamp.png")
    N = 64; strip = Image.new("RGBA", (340, 56 * N))
    for f in range(N):
        im, d = big(340, 56, (0, 0, 0, 0)); x = 22 + 296 * f / (N - 1)
        d.rounded_rectangle([4 * S, 22 * S, 336 * S, 34 * S], 6 * S, fill=(14, 15, 17)); d.rounded_rectangle([(x - 18) * S, 5 * S, (x + 18) * S, 51 * S], 5 * S, fill=(120, 125, 134), outline=(170, 175, 182), width=S); d.line([x * S, 9 * S, x * S, 47 * S], fill=INK, width=2 * S)
        strip.paste(im.resize((340, 56), Image.LANCZOS), (0, 56 * f))
    strip.save(OUT + "/slider.png", optimize=True)

    p = Page("panel"); p.grid([(52, "CART"), (53, "SOUNDS"), (54, "PRESETS"), (55, "0"), (56, "1"), (57, "2"), (46, "3"), (47, "4"), (48, "5"), (49, "6"), (35, "7"), (34, "8"), (25, "9")], 20, 254, 88, 70, 8, 0, 13)
    p.text("PERFORMANCE", 20, 350, 16, "lm")
    p.grid([(36, "VOLUME"), (37, "PAN"), (38, "TIMBRE"), (39, "KEY ZONE"), (40, "TRANSPOSE"), (41, "RELEASE")], 20, 366, 132, 70, 8, 0, 6)
    p.grid([(26, "PATCH\nSELECT"), (27, "MIDI"), (28, "EFFECTS"), (29, "REPLACE\nPROGRAM"), (30, "MULTI A"), (31, "MULTI B")], 20, 462, 132, 70, 8, 0, 6)
    p.slider("DATA ENTRY", VALUE, 900, 372); p.grid([(63, "down"), (62, "up")], 900, 440, 166, 56, 8, 0, 2); p.slider("VOLUME", VOLUME, 900, 540)
    e = Page("panel2"); e.text("MASTER", 20, 254, 16, "lm"); e.grid([(20, "MASTER"), (21, "STORAGE"), (24, "MIDI\nCONTROL")], 20, 270, 180, 70, 0, 16, 1)
    e.text("PROGRAMMING", 240, 254, 16, "lm")
    e.grid([(10, "LFO"), (12, "ENV 1"), (14, "ENV 2"), (16, "ENV 3"), (11, "PITCH"), (13, "PITCH\nMOD"), (15, "FILTERS"), (17, "OUTPUT"), (4, "WAVE"), (6, "MOD\nMIXER"), (2, "PROGRAM\nCONTROL"), (7, "EFFECTS"), (5, "SELECT\nVOICE"), (9, "COPY"), (3, "WRITE"), (8, "COMPARE")], 240, 270, 148, 70, 8, 16, 4)
    e.slider("DATA ENTRY", VALUE, 900, 282); e.grid([(63, "down"), (62, "up")], 900, 356, 166, 70, 8, 0, 2); e.slider("VOLUME", VOLUME, 900, 480)
    overlay = entry("overlay", "KnobOverlay", {"version": 1, "version ": 1, "actions": [{"version": 1, "onAction": "Focus Lost", "handler": "Focus Lost", "handleName": "Focus Lost", "additionalData": ""}], "overlayType": "Knob With Header", "scaleType": "Linear", "polarityType": "Unipolar", "showMinusSign": True, "handleName": "Data"}, "0 0 1280 800", focus="Yes")
    ring = {"version": 1, "backgroundColour": "00000000", "outlineColour": "ff5cffd6", "backgroundInset": 0.0, "outlineThickness": 2.0}
    slider = comp([entry("focus", "Focus", ring, B(0, 0, 340, 56), when="WhenFocussed"), entry("strip", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": "slider.png", "numFrames": N, "invert": False, "dragOrientation": "Horizontal", "handleName": "Data"}, B(0, 0, 340, 56))],
                  [act("Mouse Down", "Q-Link"), act("Double Click", "Show Overlay", "knob overlay"), act("Enter Pressed", "Show Overlay", "knob overlay")])
    knobs = [{"key": k, "value": comp([entry("focus", "Focus", dict(ring, backgroundColour="14ffffff"), B(0, 0, KW, KH), when="WhenFocussed"), entry("strip", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": f, "numFrames": FRAMES, "invert": False, "dragOrientation": "Vertical", "handleName": "Data"}, B(8, 0, 84, 84)), value_label(B(0, 84, KW, 26))],
                  [act("Mouse Down", "Q-Link"), act("Double Click", "Show Overlay", "knob overlay"), act("Enter Pressed", "Show Overlay", "knob overlay")])} for k, f in (("knob", "knob.png"), ("knob bi", "knobbi.png"))]
    knobs.append({"key": "number", "value": comp([entry("focus", "Focus", dict(ring, backgroundColour="14ffffff"), B(0, 0, 216, 38), when="WhenFocussed"), value_label(B(4, 0, 208, 38)),
        entry("field", "Knob", {"version": 4, "knobType": "ValueSlider", "textStyle": {"version": 1, "font": {"version": 1, "name": "Roboto", "style": "Regular", "height": 20.0}, "colour": "00000000", "justification": "horizontallyCentred verticallyCentred", "case": "Original"}, "dragOrientation": "Horizontal", "handleName": "Data"}, B(0, 0, 216, 38))], [act("Mouse Down", "Q-Link")])})
    knobs.append({"key": "cell", "value": comp([entry("focus", "Focus", dict(ring, backgroundColour="14ffffff"), B(0, 0, 74, 56), when="WhenFocussed"), value_label(B(2, 0, 70, 56)),
        entry("field", "Knob", {"version": 4, "knobType": "ValueSlider", "textStyle": {"version": 1, "font": {"version": 1, "name": "Roboto", "style": "Regular", "height": 20.0}, "colour": "00000000", "justification": "horizontallyCentred verticallyCentred", "case": "Original"}, "dragOrientation": "Vertical", "handleName": "Data"}, B(0, 0, 74, 56))],
        [act("Mouse Down", "Q-Link"), act("Double Click", "Show Overlay", "knob overlay")])})
    pages = editor(); tabs = [pg.tab(i) for i, pg in enumerate(pages)] + [p.tab(7), e.tab(7, 1)]
    strings = [{"key": "Parameter %d" % E.P(q[0]), "value": q[8]} for q in E.VOICE + E.GLOBAL if isinstance(q[8], list)] + [{"key": "Parameter %d" % E.P(k), "value": v} for k, v in (("voice", list("123456")), ("vstat", E.ONOFF), ("kb_open", E.ONOFF), ("patch", ["0 0", "0 *", "* 0", "* *"]), ("open", [str(i) for i in range(len(E.LISTS) + 1)]), ("fxcount", [str(i) for i in range(E.SLOTS + 1)]))] + [{"key": "Parameter %d" % E.P("vw%d" % i), "value": E.WAVES} for i in range(6)]
    tui = {"pageData": {"version": 1, "componentDefinitions": {"version": 2, "importFiles": [], "localComponentDefinitions": [{"key": "knob overlay", "value": comp([overlay], ignore=True)}, {"key": "slider", "value": slider}] + knobs},
                        "replacementStrings": strings, "info": {"version": 1, "type": "CompleteDescription"}, "tabs": tabs}}
    txt = json.dumps(tui, indent=1); assert txt.count('"version ": 1') == 1    # the MPC wants "version" twice here (2, then 1), or the whole page stays black
    open(OUT + "/TUI.json", "w").write(re.sub(r'"version": 1,(\s*)"version ": 1', r'"version": 2,\1"version": 1', txt))
    off = {"Q-Link %d" % n: -1 for n in range(1, 17)}; q = dict(off, **{"Q-Link 13": VALUE, "Q-Link 14": VOLUME})
    maps = []
    for t, pg in enumerate(pages):
        m = dict(off)
        for g, names in enumerate(pg.q):
            for i, k in enumerate(names): m["Q-Link %d" % (13 - 4 * g + i)] = VOLUME if k == "volume" else E.P(k)
        maps.append({"Tab": t + 1, "SubTab": 1, "Bank Direction": "RowTopDown", "Q-Links": m})
    maps += [{"Tab": 8, "SubTab": k, "Bank Direction": "RowTopDown", "Q-Links": q} for k in (1, 2)]
    json.dump({"version": 4, "info": {"version": 1, "type": "CompleteDescription"}, "Screen Mode Q-Links": {"version": 4, "map": maps}, "Program Mode Q-Links": off}, open(OUT + "/Q-Links.json", "w"), indent=1)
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
