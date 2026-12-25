"""Every edit parameter once: the plugin (src/edit_params.h, written by running this), the skin and the tests use this list.
Order is frozen: append only. Measured on OS 2.30, see docs/EDITING.md."""
import os
SCALE = [0, 1, 1, 2, 3, 4, 4, 5, 6, 7, 8, 8, 9, 10, 11, 12, 12, 13, 14, 15, 15, 16, 17, 18, 19, 19, 20, 21, 22, 22, 23, 24, 25, 26, 26, 27, 28, 29, 29, 30, 31, 32, 33, 33, 34, 35, 36, 36, 37, 38, 39, 40, 40, 41, 42, 43, 44, 44, 45, 46, 47, 47, 48, 49, 50, 51, 51, 52, 53, 54, 54, 55, 56, 57, 58, 58, 59, 60, 61, 62, 62, 63, 64, 65, 65, 66, 67, 68, 69, 69, 70, 71, 72, 72, 73, 74, 75, 76, 76, 77, 78, 79, 79, 80, 81, 82, 83, 83, 84, 85, 86, 86, 87, 88, 89, 90, 90, 91, 92, 93, 94, 94, 95, 96, 97, 97, 98, 99]    # 0..127 as the VFX shows it (0..99); negative amounts mirror it
WAVES = ['STRINGS', 'PIZZI-STR', 'GRAND-PNO', 'PIANO.VAR', 'DIGIPIANO', 'CLAVPIANO', 'ACOUS-GTR', 'GUIT.VAR1', 'GUIT.VAR2', 'GTR-HARMO', 'EL-GUITAR', 'PLUCK-GTR', 'CHUKKA-GT', 'CRUNCH-GT', 'CRUNCH-LP', 'UNI-BRASS', 'TRUMPET', 'TRUMP.VAR', 'FRENCHORN', 'FHORN.VAR', 'SAXOPHONE', 'SAX.VAR-1', 'SAX.VAR-2', 'PICK-BASS', 'POP-BASS', 'PLUCKBASS', 'DOUBLBASS', 'SYNBASS-1', 'SYNBASS-2', 'WOODFLUTE', 'CHIFFLUTE', 'OCARINA', 'VOX-OOOHS', 'VOCAL-PAD', 'MARIMBA', 'KALIMBA', 'STEELDRUM', 'DOORBELL', 'POTLID-HT', 'SYN-PLUCK', 'PLINKHORN', 'FLUTEDRUM', 'PNO-PING', 'ORCH-HIT', 'KAGONG', 'RACK-BELL', 'CRASH-CYM', 'WOODY-HIT', 'WOODBLOCK', 'TEMPL-BLK', 'DINKY-HIT', 'TOYHAMMER', 'AGOGO-BEL', 'SLINKYPOP', 'DUCT-TAPE', 'STEAMDRUM', 'BIG-BLAST', 'SPRAY-CAN', 'METALDINK', 'VOCALPERC', 'ANVIL-HIT', 'KICK-DRUM', 'SNAREDRUM', 'SPECTRL-X', 'DIGITAL-X', 'VOCAL-X', 'DOCTOR-X', 'INHARM-X', 'SYNCHRO-X', 'OMEGA-X', 'ESQBELL-X', 'FORMANT-X', 'PLANET-X', 'ELECTRO-X', 'PULSE.1-X', 'PULSE.2-X', 'RESONANT1', 'RESONANT2', 'RESONANT3', 'RESONANT4', 'ORGAN-V.1', 'ORGAN-V.2', 'ORGAN-V.3', 'ORGAN-V.4', 'SAWTOOTH', 'SQUARE', 'SINE-WAVE', 'TRIANGLE', '1+2 HARMS', '2HARM-SAW', 'FRETLESS', 'DPNO-TINE', 'BUBBAWAVE', 'CLAV-WAVE', 'CLAV.VAR', 'WOODWIND', 'WWIND.VAR', 'PIPE-ORGN', 'BRASS-ORG', 'VOCAL-BEL', 'SYNTH-BEL', 'DIGI-VOX', 'CLARINET', 'TRIANG-LP', 'ANVIL-LP', 'CLUSTR-LP', 'TUBULAR-L', 'NOISE-LP', 'ALL-WAVES']
CLASS_FIRST = [0, 15, 23, 29, 34, 47, 63, 80, 103, 108]
CLASSES = ["STRING", "BRASS", "BASS", "BREATH", "TUNED PERC", "PERCUSSION", "TRANSWAVE", "WAVEFORM", "INHARMONIC", "MULTI WAVE"]
SRC = ["LFO", "ENV 1", "ENV 2", "NOISE", "MIXER", "VELOCITY", "KEYBOARD", "TIMBRE", "PEDAL", "PITCH", "EXT CTRL", "PRESS+VEL", "WHEEL+PR", "WHEEL", "PRESSURE", "OFF"]
FXSRC = ["KEY GATE", "KEYBOARD", "VELOCITY", "PRESSURE", "PITCH WHEEL", "WHEEL", "PEDAL", "EXT CTRL", "SUSTAIN", "TIMBRE", "PATCH SEL", "OFF"]
CURVE = ["QUICKRISE", "CONVEX 1", "CONVEX 2", "CONVEX 3", "LINEAR", "CONCAVE 1", "CONCAVE 2", "CONCAVE 3", "CONCAVE 4", "LATERISE"]
SHAPER = CURVE + ["QUANT 32", "QUANT 16", "QUANT 8", "QUANT 4", "QUANT 2", "SMOOTHER"]
MODE, SHAPE = ["NORMAL", "FINISH", "REPEAT"], ["TRIANGLE", "SINE", "SINE/TRI", "POS SINE", "POS TRI", "SAWTOOTH", "SQUARE"]
SCALER = ["x0.1", "x0.2", "x0.3", "x0.4", "x0.5", "x0.6", "x0.7", "x0.8", "x0.9", "x1.0", "x1.5", "x2.0", "x3.0", "x4.0", "x6.0", "x8.0"]
ONOFF = ["OFF", "ON"]
FXTYPE = ["LARGE HALL", "ROOM REVERB 1", "DYNAMIC REVERB", "8-VOICE CHORUS 1", "CHORUS+REVERB 1", "FLANGER+REVERB 1", "SMALL HALL", "ROOM REVERB 2", "CHORUS+REVERB 2", "FLANGER+REVERB 2", "DELAY+REVERB 1",
          "DELAY+REVERB 2", "FLANGE+DLY+REV 1", "FLANGE+DLY+REV 2", "ROTO SPKR+DELAY", "CONCERT REVERB", "WARM CHAMBER", "GATED+ROOM VERBS", "DIRTY ROTO+DELAY", "DYNAMIC HALL", "8-VOICE CHORUS 2", "DLY+FLANGE+REV 3"]
# id, name, low, high, page, slot, byte, how it is stored, how it is shown or its options.  Voice settings first (byte within the voice).
VOICE = [("wclass", "Wave Class", 0, 9, 7, 1, 75, "HI", CLASSES), ("wave", "Wave", 0, 108, 7, 0, 74, "U", WAVES), ("wdelay", "Wave Delay", 0, 251, 7, 2, 79, "U", "RAW"),
    ("wstart", "Wave Start", 0, 127, 7, 3, 77, "U7", "LEVEL"), ("wvel", "Vel Start Mod", -127, 127, 7, 4, 76, "S", "AMOUNT"), ("wdir", "Direction", 0, 1, 7, 5, 75, "BIT0", ["FORWARD", "REVERSE"]),
    ("tstart", "Transwave Start", 0, 127, 8, 3, 77, "U7", "LEVEL"), ("tsrc", "Transwave Source", 0, 15, 8, 4, 75, "LO", SRC), ("tamt", "Transwave Mod", -127, 127, 8, 5, 76, "S", "AMOUNT"),
    ("mstart", "Loop Start", 0, 242, 10, 3, 77, "U", "RAW"), ("mlen", "Loop Length", 1, 243, 10, 4, 76, "U", "RAW"), ("mdir", "Loop Direction", 0, 1, 10, 5, 75, "BIT0", ["FORWARD", "REVERSE"]),
    ("oct", "Octave", -4, 4, 11, 0, 42, "OCT", "SIGNED"), ("semi", "Semitone", -11, 11, 11, 1, 42, "SEMI", "SIGNED"), ("fine", "Fine", -127, 127, 11, 2, 43, "S", "AMOUNT"), ("ptable", "Pitch Table", 0, 1, 11, 4, 44, "U", ["SYSTEM", "ALL C4"]),
    ("psrc", "Pitch Source", 0, 15, 12, 1, 47, "LO", SRC), ("pamt", "Pitch Mod", -99, 99, 12, 2, 48, "S", "SIGNED"), ("glide", "Glide", 0, 4, 12, 3, 47, "HI", ["NONE", "PEDAL", "MONO", "LEGATO", "TRIGGER"]),
    ("penv", "Pitch Env 1", -127, 127, 12, 4, 45, "S", "AMOUNT"), ("plfo", "Pitch LFO", -127, 127, 12, 5, 46, "S", "AMOUNT"),
    ("f1poles", "Filter 1 Type", 0, 1, 13, 0, 52, "BIT4", ["LOW PASS / 2", "LOW PASS / 3"]), ("f1cut", "Filter 1 Cutoff", 0, 127, 13, 1, 49, "U7", "RAW"), ("f1kbd", "Filter 1 Kbd", -127, 127, 13, 2, 50, "S", "AMOUNT"),
    ("f1env", "Filter 1 Env 2", -127, 127, 13, 5, 51, "S", "AMOUNT"), ("f1src", "Filter 1 Source", 0, 15, 13, 3, 52, "LO", SRC), ("f1amt", "Filter 1 Mod", -127, 127, 13, 4, 53, "S", "AMOUNT"),
    ("f2pass", "Filter 2 Type", 0, 1, 14, 0, 52, "BIT5", ["HIGH PASS", "LOW PASS"]), ("f2cut", "Filter 2 Cutoff", 0, 127, 14, 1, 54, "U7", "RAW"), ("f2kbd", "Filter 2 Kbd", -127, 127, 14, 2, 55, "S", "AMOUNT"),
    ("f2env", "Filter 2 Env 2", -127, 127, 14, 5, 56, "S", "AMOUNT"), ("f2src", "Filter 2 Source", 0, 15, 14, 3, 57, "LO", SRC), ("f2amt", "Filter 2 Mod", -127, 127, 14, 4, 58, "S", "AMOUNT"),
    ("vol", "Voice Volume", 0, 127, 15, 0, 62, "U7", "LEVEL"), ("vsrc", "Volume Source", 0, 15, 15, 1, 63, "LO", SRC), ("vamt", "Volume Mod", -127, 127, 15, 2, 64, "S", "AMOUNT"), ("kscale", "Key Scale", -128, 127, 15, 3, 59, "S", "ZONE"),
    ("klo", "Low Key", 21, 108, 15, 5, 60, "KLO", "NOTE"), ("khi", "High Key", 21, 108, 15, 5, 61, "KHI", "NOTE"), ("dest", "Output", 0, 2, 16, 2, 67, "LO", ["DRY", "FX1", "FX2"]), ("pan", "Pan", 0, 127, 16, 3, 65, "U7", "LEVEL"),
    ("pansrc", "Pan Source", 0, 15, 16, 4, 63, "HI", SRC), ("panamt", "Pan Mod", -127, 127, 16, 5, 66, "S", "AMOUNT"), ("gain", "Pre-Gain", 0, 1, 17, 0, 62, "BIT7", ONOFF), ("prio", "Priority", 0, 2, 17, 2, 67, "HI", ["LOW", "MEDIUM", "HIGH"]),
    ("vthr", "Vel Threshold", -127, 127, 17, 5, 82, "S", "SIGNED"),
    ("lrate", "LFO Rate", 0, 99, 18, 0, 72, "U", "RAW"), ("lrsrc", "LFO Rate Source", 0, 15, 18, 1, 70, "LO", SRC), ("lramt", "LFO Rate Mod", -127, 127, 18, 2, 71, "S", "AMOUNT"), ("ldepth", "LFO Depth", 0, 127, 18, 3, 69, "U7", "LEVEL"),
    ("ldsrc", "LFO Depth Source", 0, 15, 18, 4, 68, "LO", SRC), ("ldelay", "LFO Delay", 0, 99, 18, 5, 73, "U", "RAW"), ("lshape", "LFO Shape", 0, 6, 19, 1, 68, "HI", SHAPE), ("lreset", "LFO Restart", 0, 1, 19, 2, 70, "HI", ONOFF), ("noise", "Noise Rate", 0, 127, 19, 5, 78, "U7", "LEVEL"),
    ("mix1", "Mixer Source 1", 0, 15, 6, 1, 80, "LO", SRC), ("mix2", "Mixer Source 2", 0, 15, 6, 2, 81, "LO", SRC), ("mscale", "Mixer Scale", 0, 15, 6, 4, 81, "HI", SCALER), ("mshape", "Mixer Shape", 0, 15, 6, 5, 80, "HI", SHAPER)]
for e in range(3):
    b, p, i, n = 14 * e, 20 + 3 * e, "e%d" % (e + 1), "Env %d " % (e + 1)
    VOICE += [(i + "l%d" % k, n + ("Initial", "Peak", "Break 1", "Break 2", "Sustain")[k], 0, 127, p, k + 1, b + 2 * k, "U7", "LEVEL") for k in range(5)]
    VOICE += [(i + "t%d" % k, n + ("Attack", "Decay 1", "Decay 2", "Decay 3")[k], 0, 99, p + 1, k + 1, b + 2 * k + 1, "U", "RAW") for k in range(4)]
    VOICE += [(i + "rel", n + "Release", -99, 99, p + 1, 5, b + 9, "S", "SIGNED"), (i + "kbd", n + "Kbd Track", -127, 127, p + 2, 0, b + 12, "S", "AMOUNT"), (i + "vlev", n + "Vel Level", 0, 127, p + 2, 4, b + 10, "U7", "LEVEL"),
              (i + "vatk", n + "Vel Attack", 0, 127, p + 2, 5, b + 11, "U7", "LEVEL"), (i + "mode", n + "Mode", 0, 2, p + 2, 3, b + 13, "HI", MODE), (i + "curve", n + "Vel Curve", 0, 9, p + 2, 2, b + 13, "LO", CURVE)]
GLOBAL = [("bend", "Bend Range", 0, 13, 5, 2, 515, "LO", [str(n) for n in range(13)] + ["GLOBAL"]), ("dmult", "Delay Mult", 0, 3, 5, 3, 515, "HI", ["x1", "x2", "x4", "x8"]), ("restrike", "Restrike", 0, 99, 5, 4, 516, "U", "RAW"),
    ("gtime", "Glide Time", 0, 99, 5, 5, 514, "U", "RAW"), ("ptsw", "Prog Pitch Table", 0, 1, 5, 1, 513, "U", ONOFF), ("fxtype", "Effect", 0, 21, 29, 1, 529, "U", FXTYPE), ("fx1", "FX1 Mix", 0, 127, 29, 4, 527, "U7", "LEVEL"), ("fx2", "FX2 Mix", 0, 127, 29, 5, 528, "U7", "LEVEL")]
# the ten knobs that mean something else for every effect: label, low, high, page, slot, byte, stored, shown
dec, hfc, hfd = ("DECAY", 0, 99, 29, 2, 519, "U", "RAW"), ("HF CUT", 0, 1, 31, 5, 521, "BIT7", ONOFF), ("HF DAMP", 0, 99, 31, 5, 520, "U", "RAW")
pre, early, wet = ("PRE-DELAY", 0, 250, 30, 2, 521, "U", "RAW"), ("EARLY REFL", 0, 127, 30, 5, 522, "U7", "LEVEL"), ("FX2 MODE", 0, 1, 31, 2, 523, "HI", ["STEREO", "L WET R DRY"])
rate, src = ("RATE", 0, 99, 30, 0, 521, "U7", "RAW"), lambda p, s: ("MOD SOURCE", 0, 11, p, s, 523, "LO", FXSRC)
hall, dyn = [dec, pre, early, hfd, wet], [dec, pre, early, hfd, ("DECAY MOD", -128, 127, 30, 1, 524, "S", "AMOUNT"), src(30, 3), wet]
cho = [rate, ("DEPTH", 0, 127, 30, 1, 522, "U7", "LEVEL"), ("DELAY", 0, 100, 30, 2, 526, "U", "RAW"), ("FEEDBACK", -127, 127, 30, 3, 520, "S", "AMOUNT"), wet]
chorev = [rate, ("DEPTH", 0, 127, 30, 1, 522, "U7", "LEVEL"), ("DELAY", 0, 250, 30, 2, 526, "U", "RAW"), ("CHORUS MIX", 0, 127, 30, 5, 520, "U7", "LEVEL"), dec, ("RATE MOD", -127, 127, 30, 3, 524, "S", "AMOUNT"), ("DEPTH MOD", -127, 127, 30, 4, 525, "S", "AMOUNT"),
          src(31, 2), ("SHAPE", 0, 1, 31, 1, 523, "HI", ["SINE", "TRIANGLE"]), hfc]
flarev = [rate, ("MIN", 0, 127, 30, 1, 522, "U7", "RAW"), ("MAX", 0, 127, 30, 2, 526, "U7", "RAW"), ("FEEDBACK", -127, 127, 31, 2, 520, "S", "AMOUNT"), dec, ("MIN MOD", -127, 127, 30, 4, 525, "S", "AMOUNT"), ("MAX MOD", -127, 127, 30, 5, 524, "S", "AMOUNT"),
          src(30, 3), ("FLANGE MIX", 0, 15, 31, 0, 523, "HI", "NIBBLE"), hfc]
dlyrev = [("TIME", 0, 250, 30, 0, 524, "U", "DOUBLE"), ("REGEN", -127, 127, 30, 1, 525, "S", "AMOUNT"), ("DELAY MIX", 0, 127, 30, 5, 521, "U7", "LEVEL"), dec, ("TIME MOD", -127, 127, 30, 3, 522, "S", "AMOUNT"), ("REGEN MOD", -127, 127, 30, 4, 526, "S", "AMOUNT"), src(31, 2), hfc]
fdr = [rate, ("MIN", 0, 127, 30, 1, 522, "U7", "RAW"), ("MAX", 0, 127, 30, 2, 526, "U7", "RAW"), ("FEEDBACK", -127, 127, 30, 3, 520, "S", "AMOUNT"), dec, ("DELAY TIME", 0, 200, 31, 0, 524, "U", "DOUBLE"), ("REGEN", -127, 127, 31, 1, 525, "S", "AMOUNT"), ("DELAY MIX", 0, 127, 31, 2, 523, "U7", "LEVEL"), hfc]
def roto(a, b): return [("SLOW", 0, 99, 30, 0, 524, "U", "RAW"), ("FAST", 0, 99, 30, 1, 525, "U", "RAW"), a, b, ("DELAY", 0, 250, 29, 2, 526, "U", "RAW"), ("REPEATS", -127, 127, 31, 2, 522, "S", "AMOUNT"), ("AMOUNT", -127, 127, 31, 3, 520, "S", "AMOUNT"), ("LAG", 0, 100, 31, 0, 519, "U", "RAW"), src(30, 4), ("MODE", 0, 2, 30, 5, 523, "HI", ["CONTINUOUS", "SWITCH", "TOGGLE"])]
big = [dec, pre, ("DIFFUSION", 0, 127, 30, 1, 526, "U7", "LEVEL"), hfd, ("EARLY REFL", 0, 127, 30, 4, 522, "U7", "LEVEL"), ("EARLY TIME", 0, 200, 30, 5, 525, "U", "RAW"), ("LF DECAY", -127, 127, 31, 3, 524, "S", "AMOUNT"), wet]
gate = [("GATE TIME", 0, 200, 30, 0, 522, "U", "RAW"), ("SLOPE", 0, 100, 30, 1, 523, "U", "RAW"), ("THRESHOLD", 0, 127, 30, 2, 525, "U7", "LEVEL"), ("RELEASE", 0, 200, 30, 5, 524, "U", "RAW"), ("GATE PRE-DLY", 0, 200, 30, 4, 526, "U", "RAW"), dec, ("ROOM PRE-DLY", 0, 250, 31, 2, 521, "U", "RAW"), hfd]
r14, r18 = roto(("LO ROTOR", 0, 1, 30, 2, 521, "BIT7", ONOFF), ("WIDTH", 0, 127, 31, 5, 521, "U7", "LEVEL")), roto(("OVERDRIVE", 0, 15, 30, 2, 521, "HI", "NIBBLE"), ("LO ROTOR VOL", 0, 15, 31, 5, 521, "LO", "NIBBLE"))
FX = [hall, hall, dyn, cho, chorev, flarev, hall, hall, chorev, flarev, dlyrev, dlyrev, fdr, fdr, r14, big, big, gate, r18, dyn, cho, fdr]; SLOTS = 10
# parameter numbers
EDIT = 162; NV, NG = len(VOICE), len(GLOBAL); FXKNOB = EDIT + NV + NG; UI = FXKNOB + SLOTS
UIP = ["voice", "von1", "von2", "von3", "von4", "von5", "von6", "vstat", "bank", "tile", "prev", "next", "patch", "timbre", "release", "open", "fxcount"]
TEXT = UI + len(UIP); T_SOUND, T_VOICE, T_WAVE, T_TILES = 0, 16, 28, 37; NTEXT = T_TILES + 66
# favourites and the naming keyboard: +FAV, -FAV, the favourite in use, keyboard open, 11 cells for the name, 40 keys
FAV = TEXT + NTEXT; FAVP = ["fav_add", "fav_del", "favnow", "kb_open"]; KBNAME = FAV + len(FAVP); KEYS = KBNAME + 11
KEYCAPS = list("1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM") + ["SPACE", "DELETE", "SAVE"]; VWAVE = KEYS + len(KEYCAPS); COUNT = VWAVE + 6; FAVS = 64    # then the six voices' wave names
def P(i):
    for k, e in enumerate(VOICE + GLOBAL):
        if e[0] == i: return EDIT + k
    if i in FAVP: return FAV + FAVP.index(i)
    if i.startswith("key_"): return KEYS + int(i[4:])
    if i.startswith("vw"): return VWAVE + int(i[2:])
    return FXKNOB + int(i[2:]) if i.startswith("k_") else UI + UIP.index(i)
def options(i):
    for e in VOICE + GLOBAL:
        if e[0] == i: return e[8]
# pick-lists: open = 1 + index
LISTS = ["wclass", "wave", "tsrc", "ptable", "psrc", "glide", "f1src", "f2src", "vsrc", "pansrc", "dest", "prio", "lrsrc", "ldsrc", "lshape", "mix1", "mix2", "mscale", "mshape", "e1mode", "e1curve", "e2mode", "e2curve", "e3mode", "e3curve", "bend", "dmult", "ptsw", "fxtype"]
def main():
    sets = []
    def opts(o):
        if not isinstance(o, list): return "-1"
        if o not in sets: sets.append(o)
        return str(sets.index(o))
    def row(e, names=True):
        lab = '"%s", "%s"' % (e[0], e[1]) if names else '"", "%s"' % e[0]; r = e[2:] if names else e[1:]
        return "\t{ %s, %d, %d, %d, %d, %d, D_%s, F_%s, %s }," % (lab, r[0], r[1], r[2], r[3], r[4], r[5], "OPTIONS" if isinstance(r[6], list) else r[6], opts(r[6]))
    v, g = [row(e) for e in VOICE], [row(e) for e in GLOBAL]; fx = ["\t{ %d, {\n%s } }," % (len(t), "\n".join(row(e, False) for e in t)) for t in FX]
    assert max(map(len, FX)) <= SLOTS
    q = lambda l: "{ " + ", ".join('"%s"' % x for x in l) + " }"
    h = ["// Written by tools/params.py: do not edit.", "#pragma once", "#include <cstdint>", "enum { D_U, D_U7, D_S, D_HI, D_LO, D_BIT0, D_BIT4, D_BIT5, D_BIT7, D_OCT, D_SEMI, D_KLO, D_KHI };", "enum { F_RAW, F_LEVEL, F_AMOUNT, F_SIGNED, F_ZONE, F_NOTE, F_NIBBLE, F_DOUBLE, F_OPTIONS };",
         "struct Edit { const char *id, *name; int lo, hi, page, slot, byte, stored, shown, options; };", "struct FxPage { int n; Edit e[%d]; };" % SLOTS,
         "enum { P_EDIT = %d, NV = %d, NG = %d, P_FX = %d, FXK = %d, P_UI = %d, P_TEXT = %d, NTEXT = %d, P_FAV = %d, P_KBNAME = %d, P_KEYS = %d, NKEYS = %d, FAVS = %d, P_VWAVE = %d, P_END = %d };" % (EDIT, NV, NG, FXKNOB, SLOTS, UI, TEXT, NTEXT, FAV, KBNAME, KEYS, len(KEYCAPS), FAVS, VWAVE, COUNT), "static const char KEYCAPS[] = \"%s\";" % "".join(k for k in KEYCAPS if len(k) == 1),
         "enum { %s, UI_COUNT };" % ", ".join("U_" + u.upper() for u in UIP), "enum { E_WAVE = %d, E_CLASS = %d, E_OCT = %d, E_SEMI = %d, E_FXTYPE = NV + %d };" % ([e[0] for e in VOICE].index("wave"), 0, [e[0] for e in VOICE].index("oct"), [e[0] for e in VOICE].index("semi"), [e[0] for e in GLOBAL].index("fxtype")),
         "static const int LISTS = %d;" % len(LISTS), "static const uint8_t SHOWN[128] = { %s };" % ", ".join(map(str, SCALE)), "static const Edit EDITS[NV + NG] = {"] + v + g + ["};", "static const FxPage FXPAGES[%d] = {" % len(FX)] + fx + ["};"]
    h += ["static const char *const OPT%d[] = %s;" % (i, q(o)) for i, o in enumerate(sets)] + ["static const char *const *const OPTIONS[] = { %s };" % ", ".join("OPT%d" % i for i in range(len(sets))), ""]
    open(os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + "/src/edit_params.h", "w").write("\n".join(h)); print("parameters:", COUNT, "edit", NV, NG, "lists", len(LISTS))
if __name__ == "__main__": main()
