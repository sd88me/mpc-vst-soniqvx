"""Every kind of object in skins/TUI.json must have the same keys, in the same order, as in skins that work on the MPC. usage: skin_check.py <working TUI.json>..."""
import json, sys
def shapes(f):
    out = set()
    def walk(o, path, typ):
        if isinstance(o, tuple):
            keys = tuple(k for k, _ in o); d = dict(o); kind = typ if path == "data" else ""
            out.add((path, kind if kind in KNOWN else "part" if kind else "", keys))
            for k, v in o: walk(v, k, d.get("type"))
        elif isinstance(o, list):
            for x in o: walk(x, path, typ)
    walk(json.load(open(f), object_pairs_hook=tuple), "", None); return out
KNOWN = {"Image", "Button", "Knob", "KnobOverlay", "Focus", "Label", "Envelope"}
good = set().union(*(shapes(f) for f in sys.argv[1:])); bad = shapes("skins/TUI.json") - good
for b in sorted(bad): print("not in any working skin:", b)
print("FAILED" if bad else "PASSED"); sys.exit(bool(bad))
