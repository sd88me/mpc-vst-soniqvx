// Sends every value to every parameter slot and prints what the firmware accepts and where it lands. usage: sweep <romdir> <first page> <last page> [wave class]
#include "../src/engine/machine.h"
#include <cstdio>
#include <cstdlib>
#include <map>
static Machine *m;
static void run(double ms) { m->enter(); for (int n = ms * 29.762; n--;) { int32_t l, r; m->tick(l, r); } m->leave(); }
static void sx(std::initializer_list<int> d) { for (int b : { 0xf0, 0x0f, 5, 0, 0, 0 }) m->midi(b); for (int b : d) { m->midi(b >> 4 & 15); m->midi(b & 15); } m->midi(0xf7); }
static void press(int b) { m->panel.button(b, true); run(80); m->panel.button(b, false); run(250); }
static std::vector<uint8_t> prog() { const uint8_t *r = m->ram.data(); const uint32_t p = r[0x87a5] << 16 | r[0x87a6] << 8 | r[0x87a7]; std::vector<uint8_t> v(530); for (int i = 0; i < 530; i++) v[i] = m->rd8((p + 2 * i) & 0xffffff); return v; }
static void set(int page, int slot, int v) { sx({ 1, 0, page, slot, v >> 8 & 255, v & 255 }); run(24); }
int main(int c, char **v) {
	m = new Machine; std::string e; if (!m->load(Machine::VFX, v[1], e)) return puts(e.c_str());
	std::vector<uint8_t> o; m->midiOut = &o; m->reset(); run(3500); press(24); press(24); press(42); press(62); press(53);
	set(13, 1, 60); set(13, 1, 61); if (c > 4) set(7, 1, atoi(v[4]));
	const auto base = prog(); std::vector<uint8_t> snap; run(50); m->save(snap);
	for (int page = atoi(v[2]); page <= atoi(v[3]); page++) for (int slot = 0; slot < 6; slot++) {
		std::map<int, std::pair<int, int>> bytes; int lo = 999, hi = -999, n = 0; std::string err; std::map<int, std::vector<int>> val; std::vector<uint8_t> prev = base;
		m->restore(snap.data(), snap.size()); o.clear();
		for (int x = -128; x <= 255; x += (x > -124 && x < -4) || (x > 20 && x < 90) || (x > 130 && x < 245) ? 5 : 1) {
			o.clear(); set(page, slot, x); const bool bad = o.size() > 6 && o[5] == 1; const auto p = prog(); bool ch = false;
			for (int i = 0; i < 530; i++) if (p[i] != base[i] || p[i] != prev[i]) { ch = true; val[i]; }
			for (auto &b : val) b.second.push_back(p[b.first]);
			if (!bad && (ch || p != prev)) { lo = std::min(lo, x); hi = std::max(hi, x); n++; }
			if (!bad) { bytes[x] = { val.empty() ? -1 : val.begin()->first, val.empty() ? 0 : p[val.begin()->first] }; }
			prev = p;
		}
		printf("p%02d s%d accepted %zu", page, slot, bytes.size()); if (!bytes.empty()) printf(" [%d..%d]", bytes.begin()->first, bytes.rbegin()->first);
		printf(" bytes:"); int k = 0; for (auto &b : val) if (k++ < 9) printf(" %d", b.first);
		printf(" map:"); k = 0; int every = std::max<int>(1, bytes.size() / 9); for (auto &b : bytes) if (k++ % every == 0) printf(" %d>%02x", b.first, b.second.second); puts("");
	}
}
