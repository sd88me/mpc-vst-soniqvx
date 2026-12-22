// Four engines playing different notes: alone, then swapped between threads block by block. Output must be identical. Also resampler tone quality.
#include "../src/engine/engine.h"
#include <cstdio>
#include <thread>
static constexpr int N = 128, BLOCKS = 44100 * 6 / N;
static void block(Engine &e, int i, int b, std::vector<float> &o) {
	if (b == 44100 * 7 / 2 / N) { e.m.midi(0x90); e.m.midi(48 + 7 * i); e.m.midi(100); }
	float l[N], r[N]; e.render(l, r, N); o.insert(o.end(), l, l + N); o.insert(o.end(), r, r + N);
}
int main(int, char **v) {
	std::vector<float> solo[4], multi[4]; std::string err;
	const auto make = [&] { auto *e = new Engine; if (!e->m.load(Machine::VFX, v[1], err)) { puts(err.c_str()); exit(1); } e->setRate(44100); e->reset(); return e; };
	{ std::vector<std::thread> t; for (int i = 0; i < 4; i++) t.emplace_back([&, i] { Engine *e = make(); for (int b = 0; b < BLOCKS; b++) block(*e, i, b, solo[i]); }); for (auto &x : t) x.join(); }
	Engine *e[4]; for (auto &x : e) x = make();
	for (int b = 0; b < BLOCKS; b += 64) {    // two threads, two engines each, pairs change every 64 blocks
		const int k = b / 64 % 3 + 1;
		const auto job = [&](int x, int y) { for (int c = b; c < std::min(b + 64, BLOCKS); c++) { block(*e[x], x, c, multi[x]); block(*e[y], y, c, multi[y]); } };
		int o[2], n = 0; for (int i = 1; i < 4; i++) if (i != k) o[n++] = i;
		std::thread t1(job, 0, k), t2(job, o[0], o[1]); t1.join(); t2.join();
	}
	bool ok = true, distinct = solo[0] != solo[1]; float peak = 0;
	for (int i = 0; i < 4; i++) { ok &= solo[i] == multi[i]; for (float x : solo[i]) peak = std::max(peak, std::abs(x)); }
	printf("%s: 4 engines across threads, distinct=%d peak=%.3f\n", ok && distinct && peak > .05 ? "PASSED" : "FAILED", distinct, peak);
	return !ok;
}
