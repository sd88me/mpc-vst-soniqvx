// Sends one sound to the VFX as a program dump and shows where it lands. usage: onedump <romdir>
#include "../src/engine/machine.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#ifndef BUTTONS
#define BUTTONS { 50, 53 }
#endif
static Machine *m; static double peak; static void run(double ms) { m->enter(); for (int n = ms * 29.762; n--;) { int32_t l, r; m->tick(l, r); peak = std::max(peak, std::fabs(double(l))); } m->leave(); }
static uint32_t ptr() { return m->ram[0x87a5] << 16 | m->ram[0x87a6] << 8 | m->ram[0x87a7]; }
static std::vector<uint8_t> get() { std::vector<uint8_t> v; for (int i = 0; i < 530; i++) v.push_back(m->rd8(ptr() + 2 * i)); return v; }
static void show(const char *w) { printf("%-12s ptr %06x number %3d fx %d name %.11s |%s|%s|\n", w, ptr(), m->ram[0x87a4], get()[529], (char *)get().data() + 498, m->panel.text[0], m->panel.text[1]); }
static void dump(const std::vector<uint8_t> &v) { for (int b : { 0xf0, 0x0f, 5, 0, 0, 2 }) m->midi(b); for (uint8_t b : v) { m->midi(b >> 4); m->midi(b & 15); } m->midi(0xf7); }
int main(int, char **a) {
	std::string e; m = new Machine; if (!m->load(Machine::VFX, a[1], e)) return puts(e.c_str());
	std::vector<uint8_t> out; m->midiOut = &out; m->reset(); run(4000); show("boot");
	const auto pc = [](int n) { m->midi(0xc0); m->midi(n); run(1500); };
	std::vector<uint8_t> s[4]; const int from[4] = { 1, 8, 30, 59 }; for (int i = 0; i < 4; i++) { pc(from[i]); s[i] = get(); } pc(20); show("sound 20");
	std::vector<uint8_t> bank; for (int i = 0; i < 30 * 1060; i++) bank.push_back(m->ram[0x3c8 + i]);
	const auto tap = [](int b) { m->panel.button(b, true); run(70); m->panel.button(b, false); run(40); };
	m->ram[0xce0b] = 1;
	for (int b : BUTTONS) {
		for (int i = 0; i < 2; i++) {
			dump(s[i * 2]); double t = 0; while (t < 3000 && !strstr(m->panel.text[1], "*EXIT*")) { run(5); t += 5; } printf("exit shown after %.0f ms, landed %d\n", t, get() == s[i * 2]); run(i * 30); tap(b); run(200); show("exit"); printf("  kept %d\n", get() == s[i * 2]);
			peak = 0; for (int x : { 0x90, 60, 100 }) m->midi(x); run(600); for (int x : { 0x80, 60, 0 }) m->midi(x); run(300); printf("  peak %.0f\n", peak);
		}
		pc(12); show("sound 12");
		if (m->ram[0x87a4] == 12) printf("button %d leaves the page\n", b);
	}
	int d = 0; for (size_t i = 0; i < bank.size(); i++) d += bank[i] != m->ram[0x3c8 + i]; printf("internal sounds changed: %d bytes\n", d); pc(5); show("sound 5");
}
