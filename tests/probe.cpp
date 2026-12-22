// Finds how the firmware takes parameter changes and where it keeps the program being edited. usage: probe <romdir>
#include "../src/engine/machine.h"
#include <cstdio>
static Machine *m;
static void run(double ms) { m->enter(); for (int n = ms * 29.762; n--;) { int32_t l, r; m->tick(l, r); } m->leave(); }
static void sx(std::initializer_list<int> d, bool nib = true) { for (int b : { 0xf0, 0x0f, 5, 0, 0, 0 }) m->midi(b); for (int b : d) { if (nib) m->midi(b >> 4 & 15); m->midi(b & (nib ? 15 : 127)); } m->midi(0xf7); }
static void press(int b) { m->panel.button(b, true); run(80); m->panel.button(b, false); run(250); }
static void show(const char *w) { printf("%-26s|%s|%s|\n", w, m->panel.text[0], m->panel.text[1]); }
static void out(std::vector<uint8_t> &o) { printf("   out %zu:", o.size()); for (size_t i = 0; i < o.size() && i < 24; i++) printf(" %02x", o[i]); puts(""); }
int main(int, char **v) {
	m = new Machine; std::string e; if (!m->load(Machine::VFX, v[1], e)) { puts(e.c_str()); return 1; }
	std::vector<uint8_t> o; m->midiOut = &o; m->reset(); run(3500); show("boot"); o.clear();
	press(24); press(24); press(42); show("sys-ex field"); run(1000);
	auto r0 = m->ram; run(700); auto r1 = m->ram; press(62); show("after UP"); auto r2 = m->ram; press(63); show("after DOWN"); auto r3 = m->ram; press(62); auto r4 = m->ram; show("UP again");
	for (size_t a = 0; a < r0.size(); a++) if (r0[a] == r1[a] && r1[a] == r3[a] && r2[a] == r4[a] && r2[a] != r1[a]) printf("  %04zx: %02x -> %02x\n", a, r1[a], r2[a]);
	press(53); show("SOUNDS"); o.clear();
	for (int nib : { 1, 0 }) { sx({ 5 }, nib); run(900); printf("dump request nib=%d", nib); show(""); out(o); if (o.size() > 1000) break; o.clear(); }
	if (o.size() < 1000) { press(24); show("MIDI CONTROL"); press(24); show("MIDI CONTROL 2"); press(24); show("again"); return 0; }
	std::vector<uint8_t> prog; for (size_t i = 6; i + 1 < o.size() && prog.size() < 530; i += 2) prog.push_back(o[i] << 4 | o[i + 1]);
	printf("program '%.11s' bytes %zu\n", (char *)&prog[498], prog.size());
	const auto find = [&](const char *w) { for (size_t a = 0; a + 530 <= m->ram.size(); a++) if (!memcmp(&m->ram[a], prog.data(), 530)) printf("  %s: in RAM at %04zx\n", w, a); };
	find("before edit");
	auto before = m->ram; o.clear(); sx({ 1, 0, 13, 1, 0, 33 }); run(400); show("filter 1 cutoff = 33"); out(o);
	o.clear(); sx({ 5 }); run(900); std::vector<uint8_t> p2; for (size_t i = 6; i + 1 < o.size() && p2.size() < 530; i += 2) p2.push_back(o[i] << 4 | o[i + 1]);
	for (size_t i = 0; i < p2.size(); i++) if (p2[i] != prog[i]) printf("  dump byte %zu: %d -> %d\n", i, prog[i], p2[i]);
	if (const char *d = getenv("PROBE_OUT")) { const auto put = [&](const char *n, const std::vector<uint8_t> &b) { FILE *f = fopen((std::string(d) + "/" + n).c_str(), "wb"); fwrite(b.data(), 1, b.size(), f); fclose(f); };
		put("ram", m->ram); put("before", before); put("prog", p2); put("os", m->os);
		const auto dump = [&] { o.clear(); sx({ 5 }); run(900); std::vector<uint8_t> q; for (size_t i = 6; i + 1 < o.size() && q.size() < 530; i += 2) q.push_back(o[i] << 4 | o[i + 1]); return q; };
		press(42); put("prog2", dump()); put("ram2", m->ram); press(43); put("prog3", dump()); put("ram3", m->ram); }
}
