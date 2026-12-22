// Reads the VFX's own option names and effect layouts off its display. usage: harvest <romdir> checks|names|fx <first> <last>
#include "../src/engine/machine.h"
#include <cstdio>
#include <cstdlib>
static Machine *m; static std::vector<uint8_t> o, snap; static int64_t energy;
static void run(double ms) { m->enter(); energy = 0; for (int n = ms * 29.762; n--;) { int32_t l, r; m->tick(l, r); energy += abs(l) + abs(r); } m->leave(); }
static void sx(std::initializer_list<int> d) { for (int b : { 0xf0, 0x0f, 5, 0, 0, 0 }) m->midi(b); for (int b : d) { m->midi(b >> 4 & 15); m->midi(b & 15); } m->midi(0xf7); }
static void press(int b) { m->panel.button(b, true); run(80); m->panel.button(b, false); run(250); }
static std::vector<uint8_t> prog() { const uint8_t *r = m->ram.data(); const uint32_t p = r[0x87a5] << 16 | r[0x87a6] << 8 | r[0x87a7]; std::vector<uint8_t> v(530); for (int i = 0; i < 530; i++) v[i] = m->rd8((p + 2 * i) & 0xffffff); return v; }
static bool set(int voice, int page, int slot, int v, int ms = 24) { o.clear(); sx({ 1, voice, page, slot, v >> 8 & 255, v & 255 }); run(ms); return !(o.size() > 6 && o[5] == 1); }
static void back() { m->restore(snap.data(), snap.size()); }
int main(int, char **v) {
	m = new Machine; std::string e; if (!m->load(Machine::VFX, v[1], e)) return puts(e.c_str());
	m->midiOut = &o; const std::string what = v[2];
	if (what == "ready") { for (int ms = 3000; ms <= 8000; ms += 500) { m->reset(); run(ms); m->ram[0xce0b] = 1; const bool ok = set(1, 13, 1, 77); const auto p = prog(); const bool bad = !set(1, 13, 1, 999); press(15); printf("boot %d ms: accepted %d stored %d bad one refused %d first press |%s|\n", ms, ok, p[83 + 49] == 77, bad, m->panel.text[0]); } return 0; }
	if (what == "first") { m->reset(); run(4000); m->ram[0xce0b] = 1; m->save(snap); const auto b = prog();
		struct { int page, slot, v; const char *n; } T[] = { { 29, 1, 4, "type" }, { 29, 4, b[527], "fx1 same value" }, { 29, 4, 9, "fx1" }, { 29, 2, 9, "fx knob" }, { 5, 2, 7, "bend" }, { 5, 5, 7, "glide time" }, { 38, 0, 0, "voice off" }, { 7, 1, 3, "class" }, { 7, 0, 30, "wave" }, { 11, 1, 5, "semitone" }, { 15, 5, 0x3040, "keys" }, { 13, 1, b[49], "cutoff same value" }, { 6, 1, 5, "mixer" }, { 20, 2, 9, "env" } };
		for (auto &t : T) { back(); set(0, t.page, t.slot, t.v, 200); const auto p = prog(); printf("%s first: ptr %02x%02x%02x, bytes changed", t.n, m->ram[0x87a5], m->ram[0x87a6], m->ram[0x87a7]); for (int i = 0; i < 530; i++) if (p[i] != b[i]) printf(" %d", i); set(0, 29, 1, 4, 700); printf("; then type %d number %d\n", prog()[529], m->ram[0x87a4]); } return 0; }
	if (what == "hang") { for (int first : { 0, 1 }) for (int gap : { 0, 60 }) { m->reset(); run(3400); m->ram[0xce0b] = 1; if (first) set(0, 13, 1, 60, 200);
			for (int k = 0; k < (gap ? 6 : 1); k++) { sx({ 1, 0, 29, 1, 0, 4 }); run(gap ? gap : 10); } const auto t0 = m->now;
			for (int k = 0; k < 4; k++) { run(300); const auto p = prog(); for (int b : { 0x90, 60, 100 }) m->midi(b); run(100); printf("edited first %d, resend %d: type %d pc %06x ptr %02x%02x%02x energy %lld unmapped %llu queue %d\n", first, gap, p[529], m->pc(), m->ram[0x87a5], m->ram[0x87a6], m->ram[0x87a7], (long long)energy / 1000, (unsigned long long)m->unmapped, m->midiIn.size()); } (void)t0; } return 0; }
	if (what == "latency") { m->reset(); run(5000); m->ram[0xce0b] = 1; if (v[3][0] == 'p') press(53);
		const auto lat = [&](int page, int slot, int x, int at) { const int was = prog()[at]; o.clear(); sx({ 1, 0, page, slot, x >> 8 & 255, x & 255 }); int t = 0; while (t < 1500 && prog()[at] == was) { run(1); t++; } printf(" p%d s%d=%d: %d ms (ptr %02x%02x%02x, replies %zu)\n", page, slot, x, t, m->ram[0x87a5], m->ram[0x87a6], m->ram[0x87a7], o.size()); };
		lat(13, 1, 60, 49); lat(13, 1, 61, 49); lat(13, 1, 62, 49); run(500); lat(13, 1, 63, 49); lat(29, 1, 15, 529); lat(29, 4, 11, 527); lat(29, 1, 3, 529); run(1000); lat(29, 4, 12, 527); lat(13, 1, 64, 49);
		for (int gap : { 7, 8, 10, 15, 20 }) { for (int x = 1; x <= 40; x++) { sx({ 1, 0, 13, 1, 0, x }); run(gap); } int x = prog()[49], t = 0; while (t < 1000 && prog()[49] != 40) { run(1); t++; } printf(" stream every %d ms: at %d, last one in after %d ms\n", gap, x, t); run(300); sx({ 1, 0, 13, 1, 0, 0 }); run(300); }
		return 0; }
	m->reset(); run(7000); press(53);
	if (what == "checks") { m->save(snap);
		for (int f : { 0x86fa, 0xce0b }) { back(); m->ram[f] = 1; o.clear(); sx({ 5 }); run(900); printf("flag %04x alone: dump of %zu bytes\n", f, o.size()); }
	}
	m->ram[0xce0b] = 1;
	set(0, 13, 1, 60, 200); set(0, 13, 1, 61, 200); m->save(snap); const auto base = prog();
	if (what == "checks") {
		for (int k = 0; k < 6; k++) { back(); const bool ok = set(k, 13, 1, 77); const auto p = prog(); printf("voice %d accepted %d changed:", k + 1, ok); for (int i = 0; i < 530; i++) if (p[i] != base[i]) printf(" %d", i); puts(""); }
		for (int cut : { -1, 0, 127 }) { back(); for (int k = 0; k < 6; k++) { set(k, 13, 1, 100); set(k, 13, 5, 0); set(k, 13, 2, 0); set(k, 13, 4, 0); } for (int b : { 0x90, 60, 100 }) m->midi(b); run(400); if (cut >= 0) for (int k = 0; k < 6; k++) set(k, 13, 1, cut); run(200); run(300); printf("held note, cutoff -> %d: energy %lld\n", cut, (long long)energy / 1000); }
		for (int n : { 1, 7, 59 }) { back(); for (int b : { 0xc0, n }) m->midi(b); run(500); const auto p = prog(); printf("program change %d -> number %d '%.11s' |%s|\n", n, m->ram[0x87a4], (char *)&p[498], m->panel.text[0]); }
		back(); press(52); printf("CART |%s|%s|\n", m->panel.text[0], m->panel.text[1]);
		for (int t = 0; t < 4; t++) { back(); for (int k = 0; k <= t; k++) press(53); printf("SOUNDS x%d |%s|%s|\n", t + 1, m->panel.text[0], m->panel.text[1]); }
		for (int k = 0; k < 2; k++) { back(); press(5); if (k) press(43); printf("SELECT VOICE |%s|%s|\n", m->panel.text[0], m->panel.text[1]); }
		return 0;
	}
	if (what == "fxnames") { back(); set(0, 29, 1, 2, 3000); std::vector<uint8_t> s2; m->save(s2); for (int x = 0; x < 12; x++) { m->restore(s2.data(), s2.size()); set(0, 30, 3, x, 60); press(7); press(7); printf("src %d |%s|\n", x, m->panel.text[1]); }
		for (int x = 0; x < 2; x++) { m->restore(s2.data(), s2.size()); set(0, 31, 2, x, 60); press(7); press(7); press(7); printf("mode %d |%s| %02x\n", x, m->panel.text[0], prog()[523]); }
		back(); set(0, 29, 1, 14, 3000); m->save(s2); for (int x = 0; x < 3; x++) { m->restore(s2.data(), s2.size()); set(0, 30, 5, x, 60); press(7); press(7); printf("roto %d |%s|\n", x, m->panel.text[1]); }
		back(); set(0, 29, 1, 4, 3000); m->save(s2); for (int x = 0; x < 2; x++) { m->restore(s2.data(), s2.size()); set(0, 31, 1, x, 60); press(7); press(7); press(7); printf("shape %d |%s|\n", x, m->panel.text[0]); } 
		back(); set(0, 7, 0, 0, 100); m->save(s2); for (int x = 0; x < 2; x++) { m->restore(s2.data(), s2.size()); set(0, 7, 5, x, 60); press(4); printf("dir %d |%s| %02x\n", x, m->panel.text[1], prog()[75]); }
		back(); set(0, 7, 0, 108, 100); m->save(s2); for (int x = 0; x < 2; x++) { m->restore(s2.data(), s2.size()); set(0, 10, 5, x, 60); press(4); printf("mdir %d |%s| %02x\n", x, m->panel.text[1], prog()[75]); }
		return 0; }
	if (what == "scale") {
		for (int val : { 0, 31, 32, 63, 64, 95, 96, 127 }) { back(); for (int b : { 0xb0, 70, val }) m->midi(b); run(60); for (int b : { 0x90, 60, 90 }) m->midi(b); run(60); int voices = 0; for (int i = 0; i < 32; i++) voices += !(m->otis.s.v[i].control & 3); printf("patch cc %d running %d\n", val, voices); }
		for (int x = -127; x < 128; x++) { back(); set(0, 13, 4, x, 30); press(15); printf("%d:%d ", x, atoi(std::string(m->panel.text[1] + 27, 3).c_str())); } puts("");
		for (int x = 0; x < 128; x++) { back(); set(0, 15, 0, x, 30); press(17); printf("%d:%d ", x, atoi(std::string(m->panel.text[0] + 12, 2).c_str())); } puts(""); return 0; }
	if (what == "more") {
		for (int k = 0; k < 6; k++) for (int x : { 0, 1, 2 }) { back(); set(k, 38, k, x, 60); const auto p = prog(); printf("voice %d status %d: patches %02x %02x %02x %02x flags\n", k + 1, x, p[509], p[510], p[511], p[512]); }
		for (int val : { 0, 20, 40, 63, 64, 90, 100, 127, 0 }) { static bool f = false; if (!f) back(); f = true; for (int b : { 0xb0, 70, val }) m->midi(b); run(60); static std::vector<uint8_t> a = m->ram; for (int b : { 0x90, 60, 90 }) m->midi(b); run(300); int voices = 0; for (int i = 0; i < 32; i++) voices += !(m->otis.s.v[i].control & 3); printf("patch cc %d:", val); for (int i = 0x8040; i < 0x8080; i++) printf("%02x", m->ram[i]); printf(" running %d\n", voices); for (int b : { 0x80, 60, 0 }) m->midi(b); run(1500); }
		for (int cc : { 70 }) { back(); std::vector<uint8_t> a = m->ram; for (int b : { 0xb0, cc, 127 }) m->midi(b); run(100); int n = 0; printf("cc %d:", cc); for (int i = 0x8000; i < 0xf000; i++) if (m->ram[i] != a[i] && n++ < 8) printf(" %04x=%02x", i, m->ram[i]); puts(""); }
		for (int n = 0; n < 128; n += n < 58 ? 29 : 1) { back(); for (int b : { 0xc0, n }) m->midi(b); run(400); const auto p = prog(); printf("%d:%d/%02x%02x%02x '%.11s'; ", n, m->ram[0x87a4], m->ram[0x87a5], m->ram[0x87a6], m->ram[0x87a7], (char *)&p[498]); } puts("");
		back(); press(15); press(15); std::string lv, am; for (int x = 0; x < 128; x++) { set(0, 13, 4, x, 60); lv += std::string(m->panel.text[1] + 27, 3) + " "; } for (int x = -127; x < 0; x++) { set(0, 13, 4, x, 60); am += std::string(m->panel.text[1] + 27, 3) + " "; } printf("amount 0..127: %s\namount -127..-1: %s\n", lv.c_str(), am.c_str());
		back(); press(17); lv.clear(); for (int x = 0; x < 128; x++) { set(0, 15, 0, x, 60); lv += std::string(m->panel.text[0] + 12, 2) + " "; } printf("level: %s\n", lv.c_str()); printf("|%s|\n", m->panel.text[0]);
		for (int x : { -13, -12, -11, -10, 11, 12 }) { back(); printf("semi %d %d;", x, set(0, 11, 1, x)); } for (int x : { -5, -4, 4, 5 }) { back(); printf(" oct %d %d;", x, set(0, 11, 0, x)); }
		for (int x : { 0x1530, 0x3c7f, 0x7f15 }) { back(); const bool ok = set(0, 15, 5, x); const auto p = prog(); printf(" key %04x %d -> %02x %02x;", x, ok, p[60], p[61]); } 
		for (int s : { 0, 1, 2, 3, 4 }) for (int x : { 40 }) { back(); const bool ok = set(0, 15, s, x); const auto p = prog(); printf(" 15/%d %d;", s, ok); }
		for (int s : { -128, -127, -100, -99 }) { back(); printf(" kbdtrk %d %d", s, set(0, 21, 5, s)); printf(" pmod %d %d;", s, set(0, 12, 2, s)); }
		puts(""); return 0; }
	if (what == "names") {
		struct { const char *n; int page, slot, hi, button, times; } L[] = { { "modsrc", 18, 1, 15, 10, 1 }, { "lfoshape", 19, 1, 6, 10, 2 }, { "lforestart", 19, 2, 1, 10, 2 }, { "curve", 22, 2, 9, 12, 3 }, { "envmode", 22, 3, 2, 12, 3 }, { "class", 7, 1, 10, 4, 1 }, { "glide", 12, 3, 4, 13, 1 },
			{ "f1", 13, 0, 1, 15, 1 }, { "f2", 14, 0, 3, 15, 2 }, { "dest", 16, 2, 2, 17, 2 }, { "pregain", 17, 0, 1, 17, 3 }, { "prio", 17, 2, 2, 17, 3 }, { "kbd", 15, 3, 1, 17, 1 }, { "mixsrc", 6, 1, 2, 6, 1 }, { "scaler", 6, 4, 15, 6, 1 }, { "shape", 6, 5, 15, 6, 1 }, { "bend", 5, 2, 13, 2, 1 }, { "delaymult", 5, 3, 3, 2, 1 }, { "ptable", 11, 4, 1, 11, 1 }, { "dir", 7, 5, 1, 4, 1 }, { "wave", 7, 0, 108, 4, 1 } };
		for (auto &l : L) for (int x = 0; x <= l.hi; x++) { back(); const bool ok = set(0, l.page, l.slot, x); for (int k = 0; k < l.times; k++) press(l.button); printf("%s %d %d |%s|%s|\n", l.n, x, ok, m->panel.text[0], m->panel.text[1]); }
		return 0;
	}
	for (int t = atoi(v[3]); t <= atoi(v[4]); t++) { back(); printf("fx %d ok %d\n", t, set(0, 29, 1, t, 400)); for (int k = 0; k < 3; k++) { press(7); printf("  |%s|%s|\n", m->panel.text[0], m->panel.text[1]); } 
		std::vector<uint8_t> s2; back(); set(0, 29, 1, t, 10); { sx({ 1, 0, 29, 5, 0, 77 }); int w = 0; while (w < 4000 && prog()[528] != 77) { run(1); w++; } printf("  next message lands after %d ms\n", w); }
		back(); set(0, 29, 1, t, 3000); const auto b = prog(); printf("  defaults"); for (int i = 519; i < 530; i++) printf(" %d", b[i]); puts(""); m->save(s2);
		for (int page = 29; page < 32; page++) for (int slot = page == 29 ? 2 : 0; slot < 6; slot++) { int lo = 999, hi = -999, byte = -1; for (int x : { -128, -127, -99, -1, 0, 1, 2, 3, 11, 12, 15, 16, 99, 100, 101, 127, 128, 200, 201, 243, 250, 251, 255 }) { m->restore(s2.data(), s2.size()); const bool ok = set(0, page, slot, x, 40); const auto p = prog(); int at = -1; for (int i = 519; i < 530; i++) if (p[i] != b[i]) at = i; if (ok) { lo = std::min(lo, x); hi = std::max(hi, x); } if (at >= 0) byte = at; } if (byte >= 0) printf("  p%d s%d [%d..%d] byte %d\n", page, slot, lo, hi, byte); }
	}
}
