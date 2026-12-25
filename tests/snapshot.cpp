// A snapshot restored into a machine that never booted must play on exactly like the original (its echo memory cleared). usage: snapshot <romdir>
#include "../src/engine/machine.h"
#include <cstdio>
static std::vector<int32_t> run(Machine &m, int n) { std::vector<int32_t> o; m.enter(); while (n--) { int32_t l, r; m.tick(l, r); o.push_back(l); o.push_back(r); } m.leave(); return o; }
static void press(Machine &m, int b) { m.panel.button(b, true); run(m, 2400); m.panel.button(b, false); run(m, 9000); }
static void note(Machine &m, int s, int k) { m.midi(s); m.midi(k); m.midi(100); }
int main(int, char **v) {
	std::string err; auto *a = new Machine, *b = new Machine;
	if (!a->load(Machine::VFX, v[1], err) || !b->load(Machine::VFX, v[1], err)) { puts(err.c_str()); return 1; }
	a->reset(); run(*a, 29762 * 33 / 10); press(*a, 54); press(*a, 56); press(*a, 43); note(*a, 0x90, 60); run(*a, 5000);    // while a note sounds
	std::vector<uint8_t> s, s2; a->save(s); a->save(s2); const bool same = s == s2;
	const bool ok = b->restore(s.data(), s.size()) && a->restore(s.data(), s.size());
	bool eq = true; int peak = 0; std::string page = a->panel.text[0];
	for (auto *m : { a, b }) note(*m, 0x90, 67);
	auto x = run(*a, 40000), y = run(*b, 40000); eq &= x == y; { size_t i = 0; while (i < x.size() && x[i] == y[i]) i++; if (i < x.size()) printf("first difference at sample %zu of %zu: %d / %d\n", i / 2, x.size() / 2, x[i], y[i]); } for (int q : x) peak = std::max(peak, abs(q));
	for (auto *m : { a, b }) { press(*m, 57); press(*m, 42); note(*m, 0x90, 50); }
	x = run(*a, 40000); y = run(*b, 40000); eq &= x == y && !memcmp(a->panel.text, b->panel.text, sizeof a->panel.text);
	auto bad = s; bad[bad.size() / 2] ^= 1; const bool rej = !b->restore(bad.data(), bad.size()) && !b->restore(s.data(), s.size() - 9) && !b->restore(s.data(), 10);
	printf("%s: %zu bytes, stable=%d restored=%d identical=%d damaged ones refused=%d peak=%d\n  |%s|\n", ok && eq && same && rej && peak > 500 ? "PASSED" : "FAILED", s.size(), same, ok, eq, rej, peak, page.c_str());
	return !(ok && eq && same && rej);
}
