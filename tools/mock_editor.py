#!/usr/bin/env python3
"""Mock-ups of the editor pages (not the skin): docs/skin-preview/*.png."""
import math, os
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import importlib.util, re
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = ROOT + "/docs/skin-preview"; S = 2
src = open(ROOT + "/tools/make_skin.py").read().replace("\nmain()\n", "\n"); ns = {"__file__": ROOT + "/tools/make_skin.py"}; exec(compile(src, "make_skin", "exec"), ns); SEG = ns["segments"]()
INK, DIM, VFD, GLASS, RED = (228, 230, 232), (150, 155, 162), (92, 255, 214), (6, 14, 16), (255, 58, 44)
def font(px): return ImageFont.truetype(ROOT + "/tools/fonts/TitilliumWeb-SemiBold.ttf", int(px * S))
class Page:
    def __init__(s, tab, name):
        s.name = name; s.im = Image.new("RGB", (1280 * S, 800 * S), (0, 0, 0)); s.d = ImageDraw.Draw(s.im)
        for x, a, b in ((18, "TRACK", "Plugin 001"), (370, "PLUGIN", "VFX Beta"), (722, "PRESET", "TRANS-TINE")): s.t(a, x, 38, 16, "lm", DIM); s.t(b, x, 72, 28, "lm")
        s.d.rectangle([0, 110 * S, 1280 * S, 738 * S], fill=(33, 35, 38))
        for y in range(110, 738): s.d.line([0, y * S, 1280 * S, y * S], fill=tuple(int(c * (1.12 - .22 * (y - 110) / 628)) for c in (34, 36, 40)), width=S)
        tabs = ["PLAY", "WAVE", "FILTER", "OUTPUT", "MOD", "EFFECTS", "PANEL"]
        for i, t in enumerate(tabs):
            cx = (i + .5) * 1280 / 7; s.t(t, cx, 770, 20)
            if i == tab: s.d.rectangle([(cx - 70) * S, 740 * S, (cx + 70) * S, 744 * S], fill=(230, 30, 62))
        # the display: sound name, selected voice and its wave
        s.d.rounded_rectangle([20 * S, 122 * S, 720 * S, 186 * S], 4 * S, fill=GLASS, outline=(14, 15, 17), width=3 * S)
        s.vfd("INT0 TRANS-TINE", 36, 132, 21); s.vfd("V2 EL-PIANO", 442, 132, 21, under=True)
        s.t("VOICE", 742, 131, 14, "lm", DIM)
        for i in range(6): s.key(str(i + 1), 742 + i * 86, 142, 80, 44, lit=i == 1, lamp=i in (0, 1, 2))
    def t(s, t, x, y, px, a="mm", c=INK): s.d.text((x * S, y * S), t, font=font(px), fill=c, anchor=a)
    def vfd(s, text, x, y, w, under=False):
        h = w * 1.5; k = w / 30
        pts = {0: (6, 6, 6, 20), 1: (24, 6, 24, 20), 2: (6, 6, 24, 6), 3: (15, 6, 15, 20), 4: (15, 20, 6, 34), 5: (24, 20, 24, 34), 6: (6, 6, 15, 20), 7: (24, 6, 15, 20), 9: (6, 34, 24, 34), 10: (15, 20, 15, 34), 11: (15, 20, 24, 34), 13: (6, 20, 6, 34), 14: (15, 20, 24, 20), 15: (6, 20, 15, 20)}
        for n, ch in enumerate(text):
            b = SEG[ord(ch) - 32]; ox = x + n * w
            for i, (a, c, e, f) in pts.items():
                if b >> i & 1: s.d.line([(ox + (a + (20 - c) * .12) * k) * S, (y + c * k) * S, (ox + (e + (20 - f) * .12) * k) * S, (y + f * k) * S], fill=VFD, width=max(2, int(2.6 * k * S)))
            if under and ch != " ": s.d.rectangle([(ox + 3 * k) * S, (y + 40 * k) * S, (ox + 27 * k) * S, (y + 42.5 * k) * S], fill=VFD)
    def key(s, label, x, y, w, h, lit=False, lamp=None, px=16):
        s.d.rounded_rectangle([x * S, (y + 2) * S, (x + w) * S, (y + h + 2) * S], 5 * S, fill=(18, 19, 21))
        s.d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], 5 * S, fill=(112, 118, 128) if lit else (64, 67, 73), outline=(150, 156, 166) if lit else (90, 94, 102), width=S)
        dy = 0
        if lamp is not None: s.d.rounded_rectangle([(x + w / 2 - 13) * S, (y + 5) * S, (x + w / 2 + 13) * S, (y + 11) * S], 2 * S, fill=RED if lamp else (74, 26, 24)); dy = 6
        s.t(label, x + w / 2, y + h / 2 + dy, px)
    def box(s, title, x, y, w, h, q=False):
        s.d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], 5 * S, outline=(230, 30, 62) if q else (92, 96, 104), width=S * (2 if q else 1))
        tw = font(15).getlength(title) / S; s.d.rectangle([(x + 14) * S, (y - 4) * S, (x + 26 + tw) * S, (y + 4) * S], fill=(35, 37, 41)); s.t(title, x + 20, y, 15, "lm", VFD)
    def knob(s, label, val, frac, cx, cy, bi=False):
        s.t(label, cx, cy - 50, 14); r = 30
        a0, a1 = 135, 135 + 270 * frac; m = 270 if bi else 135
        s.d.arc([(cx - r - 8) * S, (cy - r - 8) * S, (cx + r + 8) * S, (cy + r + 8) * S], 135, 405, fill=(58, 62, 68), width=4 * S)
        if abs(a1 - m) > 1: s.d.arc([(cx - r - 8) * S, (cy - r - 8) * S, (cx + r + 8) * S, (cy + r + 8) * S], min(m, a1), max(m, a1), fill=VFD, width=4 * S)
        s.d.ellipse([(cx - r) * S, (cy - r + 3) * S, (cx + r) * S, (cy + r + 3) * S], fill=(14, 15, 16))
        for i in range(r): g = 78 - i; s.d.ellipse([(cx - r + i) * S, (cy - r + i) * S, (cx + r - i) * S, (cy + r - i) * S], fill=(g if i < 3 else 52 + i // 3,) * 2 + ((g if i < 3 else 55 + i // 3),))
        t = math.radians(a1); s.d.line([(cx + 12 * math.cos(t)) * S, (cy + 12 * math.sin(t)) * S, (cx + 27 * math.cos(t)) * S, (cy + 27 * math.sin(t)) * S], fill=INK, width=4 * S)
        s.t(val, cx, cy + 50, 17, c=VFD)
    def field(s, label, val, x, y, w):
        s.t(label, x + w / 2, y - 11, 14); s.d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + 38) * S], 3 * S, fill=GLASS, outline=(16, 17, 19), width=2 * S); s.t(val, x + w / 2, y + 19, 18, c=VFD)
    def env(s, title, pts, x, y, w, h, q=False):
        s.box(title, x, y, w, h, q); X, Y, W_, H_ = x + 14, y + 18, w - 28, h - 32
        s.d.rounded_rectangle([X * S, Y * S, (X + W_) * S, (Y + H_) * S], 3 * S, fill=GLASS, outline=(16, 17, 19), width=2 * S)
        for i in range(1, 6): s.d.line([(X + W_ * i / 6) * S, (Y + 6) * S, (X + W_ * i / 6) * S, (Y + H_ - 6) * S], fill=(20, 44, 42), width=S)
        P = [((X + 16 + px * (W_ - 32)) * S, (Y + 16 + (1 - py) * (H_ - 32)) * S) for px, py in pts]
        s.d.polygon(P + [(P[-1][0], (Y + H_ - 16) * S), (P[0][0], (Y + H_ - 16) * S)], fill=(12, 42, 38)); s.d.line(P, fill=VFD, width=3 * S)
        for a, b in P: s.d.ellipse([a - 8 * S, b - 8 * S, a + 8 * S, b + 8 * S], fill=GLASS, outline=VFD, width=3 * S)
    def save(s): os.makedirs(OUT, exist_ok=True); s.im.resize((1280, 800), Image.LANCZOS).save("%s/%s.png" % (OUT, s.name))
E3 = [(0, 0), (.08, 1), (.25, .72), (.42, .5), (.6, .34), (.8, .34), (1, 0)]
p = Page(0, "editor_play"); p.box("SOUNDS", 20, 212, 800, 226)
names = ["PLAY-1-NOTE", "TRANS-TINE", "SWELLSTRNGS", "BIG-MONEY", "RITUALS", "DRAWBARS-1"]
for i, n in enumerate(names):
    x, y = 36 + i % 3 * 258, 230 + i // 3 * 62; p.d.rounded_rectangle([x * S, y * S, (x + 250) * S, (y + 54) * S], 4 * S, fill=(14, 40, 38) if i == 1 else GLASS, outline=VFD if i == 1 else (16, 17, 19), width=2 * S); p.vfd(n, x + 14, y + 11, 20, under=i == 1)
for i in range(10): p.key(str(i), 36 + i * 77, 368, 71, 54, lit=i == 0, lamp=i == 0)
p.box("BANK", 836, 212, 424, 226); [p.key(n, 852 + i % 2 * 200, 230 + i // 2 * 66, 192, 56, lit=i == 0, lamp=i == 0) for i, n in enumerate(["INTERNAL", "ROM 1", "ROM 2", "PRESETS"])]; p.key("+FAV", 852, 368, 192, 54); p.key("-FAV", 1052, 368, 192, 54)
p.box("PERFORMANCE", 20, 464, 616, 134, True); [p.knob(*a, 98 + i * 153, 534) for i, a in enumerate([("VOLUME", "127", 1), ("TIMBRE", "64", .5), ("RELEASE", "+0", .5, ), ("GLIDE TIME", "20", .2)])]
p.box("PATCH SELECT", 652, 464, 608, 134); [p.key(n, 668 + i * 146, 494, 138, 80, lit=i == 0, px=20) for i, n in enumerate(["00", "0 *", "* 0", "* *"])]
p.box("PROGRAM", 20, 624, 1240, 100); [p.field(*a, 50 + i * 245, 664, 210) for i, a in enumerate([("BEND RANGE", "GLOBAL"), ("RESTRIKE", "12"), ("DELAY MULT", "x1"), ("PITCH TABLE", "NORMAL"), ("EFFECT", "CONCERT REVERB")])]; p.save()
p = Page(2, "editor_filter"); p.box("FILTER 1", 20, 212, 612, 226, True); p.key("LOW PASS / 2", 36, 230, 140, 44, lit=True, px=15); p.key("LOW PASS / 3", 36, 282, 140, 44, px=15); p.field("MOD SOURCE", "WHEEL", 36, 366, 140)
for i, a in enumerate([("CUTOFF", "84", .66), ("KEYBOARD", "+30", .62), ("ENV 2", "+58", .73), ("MOD AMT", "+20", .58)]): p.knob(*a, 244 + i * 106, 330, bi=i > 0)
p.box("FILTER 2", 648, 212, 612, 226); [p.key(n, 664 + i % 2 * 78, 230 + i // 2 * 52, 72, 44, lit=i == 0, px=14) for i, n in enumerate(["HP / 2", "HP / 1", "LP / 2", "LP / 1"])]; p.field("MOD SOURCE", "OFF", 664, 366, 150)
for i, a in enumerate([("CUTOFF", "12", .09), ("KEYBOARD", "+0", .5), ("ENV 2", "+0", .5), ("MOD AMT", "+0", .5)]): p.knob(*a, 880 + i * 103, 330, bi=i > 0)
p.env("ENVELOPE 2", E3, 20, 464, 860, 260); p.box("ENVELOPE 2 RESPONSE", 896, 464, 364, 260)
for i, a in enumerate([("VEL LEVEL", "45", .35), ("VEL ATTACK", "10", .08), ("KEYBOARD", "+12", .56)]): p.knob(*a, 960 + i * 118, 542, bi=i == 2)
p.field("MODE", "NORMAL", 916, 660, 156); p.field("VELOCITY CURVE", "CONVEX 1", 1086, 660, 156); p.save()
p = Page(1, "editor_wave"); p.box("WAVE", 20, 212, 860, 226, True); p.field("CLASS", "TRANSWAVE", 36, 250, 220); p.d.rounded_rectangle([272 * S, 250 * S, 864 * S, 288 * S], 3 * S, fill=GLASS); p.t("\u2039", 290, 268, 26, c=VFD); p.vfd("SPECTRAL-X", 450, 254, 20); p.t("\u203a", 846, 268, 26, c=VFD); p.t("WAVE", 568, 239, 14)
for i, a in enumerate([("START", "36", .28), ("MOD AMT", "+62", .74), ("DELAY", "0", 0)]): p.knob(*a, 340 + i * 124, 372, bi=i == 1)
p.field("MOD SOURCE", "ENV 1", 36, 366, 220); p.key("FORWARD", 700, 350, 80, 48, lit=True, px=13); p.key("REVERSE", 784, 350, 80, 48, px=13)
p.box("PITCH", 896, 212, 364, 226); [p.knob(*a, 960 + i * 118, 310, bi=True) for i, a in enumerate([("OCTAVE", "+0", .5), ("SEMITONE", "+7", .7), ("FINE", "+4", .52)])]; p.field("PITCH TABLE", "SYSTEM", 916, 388, 324)
p.box("PITCH MOD", 20, 464, 440, 260); [p.knob(*a, 98 + i * 142, 542, bi=True) for i, a in enumerate([("ENV 1", "+0", .5), ("LFO", "+8", .54), ("MOD AMT", "+0", .5)])]; p.field("MOD SOURCE", "OFF", 40, 660, 190); p.field("GLIDE", "LEGATO", 246, 660, 194)
p.env("ENVELOPE 1", [(0, 0), (.3, .9), (.45, .6), (.55, .75), (.68, .4), (.82, .4), (1, .1)], 476, 464, 784, 260); p.save()
