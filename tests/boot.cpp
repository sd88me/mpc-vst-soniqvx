// Boot the firmware, show the display, play a note, write a WAV. usage: boot <romdir> <out.wav> [vfx|sd1] [script...]
// script words: w<ms> wait, b<n> press button n, n<note> note on, o<note> note off, d show display
#include "../src/engine/machine.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
int main(int c, char **v) {
	auto *m = new Machine; std::string err;
	const std::string kind = c > 3 ? v[3] : "vfx";
	if (!m->load(kind == "sd1" ? Machine::SD1_32 : Machine::VFX, v[1], err)) { printf("%s\n", err.c_str()); return 1; }
	m->useEsp = !getenv("NO_ESP");
	m->reset();
	std::vector<int16_t> pcm; double secs = 0; int peak = 0;
	auto t0 = std::chrono::steady_clock::now();
	auto run = [&](double ms) { m->enter();
		for (double t = 0; t < ms / 1000;) { int32_t l, r; m->tick(l, r); const double dt = 1 / m->sampleRate(); t += dt; secs += dt;
			auto cl = [](int x) { return int16_t(x < -32768 ? -32768 : x > 32767 ? 32767 : x); };
			pcm.push_back(cl(l)); pcm.push_back(cl(r)); peak = std::max({ peak, abs(l), abs(r) }); }
		m->leave();
	};
	auto show = [&] { printf("%7.2fs pc=%06x voices=%d peak=%d unmapped=%llu(%06x)\n  |%s|\n  |%s|\n", secs, m->pc(), m->otis.voices(), peak,
		(unsigned long long)m->unmapped, m->lastUnmapped, m->panel.text[0], m->panel.text[1]); peak = 0; };
	for (int i = 4; i < c; i++) { const int n = atoi(v[i] + 1);
		switch (v[i][0]) {
			case 'w': run(n); break;
			case 'b': m->panel.button(n, true); run(80); m->panel.button(n, false); run(80); break;
			case 'n': m->midi(0x90); m->midi(n); m->midi(100); break;
			case 'o': m->midi(0x80); m->midi(n); m->midi(64); break;
			case 'd': show(); break; } }
	const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	printf("%.1f s audio in %.2f s = %.1fx real time\n", secs, wall, secs / wall);
	FILE *f = fopen(v[2], "wb"); const uint32_t sr = m->sampleRate(), n = pcm.size() * 2, a = n + 36, x16 = 16, br = sr * 4; const uint16_t fm[2] = { 1, 2 }, ba[2] = { 4, 16 };
	fwrite("RIFF", 1, 4, f); fwrite(&a, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&x16, 4, 1, f); fwrite(fm, 2, 2, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(ba, 2, 2, f);
	fwrite("data", 1, 4, f); fwrite(&n, 4, 1, f); fwrite(pcm.data(), 2, pcm.size(), f); fclose(f);
}
