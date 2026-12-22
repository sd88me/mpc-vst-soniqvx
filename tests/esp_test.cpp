// Holds the fast effects chip to the plain port: random programs through the host port, then every output and register compared.
#include "../src/engine/esp.h"
#include "ref/esp_ref.h"
#include <cstdio>
#include <cstdlib>
#include <random>
int main(int c, char **v) {
	const int programs = c > 1 ? atoi(v[1]) : 400; long samples = 0;
	std::mt19937_64 g(c > 2 ? atoi(v[2]) : 1);
	auto *a = new Esp; auto *b = new EspRef;
	for (int p = 0; p < programs; p++) {
		if (p % 16 == 0) { a->reset(); b->reset(); }
		auto host = [&](int o, uint8_t d) { a->hostWrite(o, d); b->hostWrite(o, d); };
		auto gpr = [&](int n, uint32_t x) { host(0, x >> 16); host(1, x >> 8); host(2, x); host(0xa0, n); };
		gpr(244, 0xff); gpr(245, (0x40 + g() % 0x3fff) << 8); gpr(248, 0); gpr(246, uint32_t(g()) & 0xffffff); gpr(247, uint32_t(g()) & 0xffffff);
		gpr(249, uint32_t(g()) & 0xffffff); gpr(251, uint32_t(g()) & 0xffffff);
		for (int i = 0; i < 0xc0; i++) gpr(i, uint32_t(g()) & 0xffffff);
		const int len = 20 + g() % 139;
		auto reg = [&]() -> uint64_t { const int k = g() % 8; if (k < 5) return g() % 0xc0; if (k < 7) return 234 + g() % 22; return g() & 0xff; };
		auto dst = [&]() -> uint64_t { uint64_t x; do x = reg(); while (x == 244 || x == 245); return x; };    // changing the memory size mid-run gives a zero divisor
		for (int i = 0; i <= len; i++) {
			const uint64_t op = i == len ? 15 : g() % 15;
			const uint64_t w = reg() << 40 | dst() << 32 | reg() << 24 | dst() << 16 | op << 12 | (g() & 0xff8) ;
			for (int k = 0; k < 6; k++) host(3 + k, w >> (40 - 8 * k));
			host(0xc0, i);
		}
		for (int s = 0; s < 64; s++, samples++) {
			for (int i = 0; i < 6; i++) { const int16_t x = g(); a->setSer(i, x); b->ser[i] = x; }
			a->run(); b->run();
			bool ok = true;
			for (int i = 0; i < 8; i++) ok &= a->ser(i) == b->ser[i];
			if (s % 16 == 15) for (int n = 0; n < 256; n++) { host(0x80, n); for (int k = 0; k < 9; k++) ok &= a->hostRead(k) == b->hostRead(k); }
			if (!ok) { printf("DIFFERS: program %d sample %d\n", p, s); return 1; }
		}
	}
	printf("PASSED: %d random programs, %ld samples identical\n", programs, samples);
}
