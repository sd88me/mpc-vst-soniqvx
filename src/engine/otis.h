// license:BSD-3-Clause
// copyright-holders:Aaron Giles (MAME es5506.cpp); framework-free port of the ES5505 half for this project
// Ensoniq ES5505 "OTIS" 32-voice sample player. One tick() = one output sample of all voices.
#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>

class Otis {
public:
	enum : uint32_t { STOP0 = 1, STOP1 = 2, BS = 4, LPE = 8, BLE = 0x10, IRQE = 0x20, DIR = 0x40, IRQ = 0x80,
	                  STOPMASK = 3, LOOPMASK = LPE | BLE };
	struct Voice {
		uint32_t control, freq, start, end, accum, lvol, rvol, k1, k2;
		int32_t o1n1, o2n1, o2n2, o3n1, o3n2, o4n1;
	};
	struct State { Voice v[32]; uint8_t page, active; uint16_t mode; uint8_t irqv; bool irq; } s;

	const int16_t *bank[2] = { nullptr, nullptr };    // 1M words each, host order
	uint16_t (*readPort)(void *) = nullptr;
	void *user = nullptr;

	Otis() {
		for (int i = 0; i < 256; i++) vol[i] = (((i & 15) | 16) << 11) >> (16 - (i >> 4));
		reset();
	}
	void reset() {
		memset(&s, 0, sizeof s);
		s.active = 0x1f; s.irqv = 0x80;
		for (auto &v : s.v) { v.control = STOPMASK; v.lvol = v.rvol = 0x80; }
	}
	int voices() const { return s.active + 1; }
	bool irq() const { return s.irq; }

	// out: 4 stereo channels, 16-bit range
	void tick(int32_t *out) {
		int32_t acc[8] = { 0 };
		for (int i = 0; i <= s.active; i++) {
			Voice &v = s.v[i];
			if (!(v.control & STOPMASK)) voice(v, &acc[((v.control >> 8) & 3) * 2]);
			if ((v.control & IRQ) && (s.irqv & 0x80)) { s.irqv = i; v.control &= ~IRQ; s.irq = true; }
		}
		for (int c = 0; c < 8; c++) out[c] = std::clamp(acc[c], -(1 << 19), (1 << 19) - 1) / 16;
	}

	void write(int reg, uint16_t d, uint16_t mask) {
		Voice &v = s.v[s.page & 0x1f];
		const auto put = [&](uint32_t &r, uint32_t keep) { r = (r & ~(mask & keep)) | (d & mask & keep); };
		const auto putHi = [&](uint32_t &r) { uint32_t m = uint32_t(mask & 0x1fff) << 18; r = (r & ~m) | ((uint32_t(d) << 18) & m); };
		const auto putLo = [&](uint32_t &r, uint32_t keep) { uint32_t m = (mask & keep) << 2; r = (r & ~m) | ((uint32_t(d) << 2) & m); };
		if (reg == 0x0f) { if (mask & 0xff) s.page = d & 0x7f; return; }
		if (reg == 0x0d) { if (mask & 0xff) s.active = d & 0x1f; return; }
		if (reg == 0x0e) return;
		if (s.page < 0x20) switch (reg) {
			case 0x0: v.control |= 0xf000; put(v.control, 0x0fff); break;
			case 0x1: { uint32_t m = (mask & 0xfffe) << 1; v.freq = (v.freq & ~m) | ((uint32_t(d) << 1) & m); break; }
			case 0x2: putHi(v.start); break;
			case 0x3: putLo(v.start, 0xffe0); break;
			case 0x4: putHi(v.end); break;
			case 0x5: putLo(v.end, 0xffe0); break;
			case 0x6: put(v.k2, 0xfff0); break;
			case 0x7: put(v.k1, 0xfff0); break;
			case 0x8: if (mask & 0xff00) v.lvol = d >> 8; break;
			case 0x9: if (mask & 0xff00) v.rvol = d >> 8; break;
			case 0xa: putHi(v.accum); break;
			case 0xb: putLo(v.accum, 0xffff); break;
		}
		else if (s.page < 0x40) {
			const auto pole = [&](int32_t &p) { p = int16_t((p & ~mask) | (d & mask)); };
			switch (reg) {
				case 0x0: v.control |= 0xf000; put(v.control, 0x0fff); break;
				case 0x1: pole(v.o4n1); break;
				case 0x2: pole(v.o3n1); break;
				case 0x3: pole(v.o3n2); break;
				case 0x4: pole(v.o2n1); break;
				case 0x5: pole(v.o2n2); break;
				case 0x6: pole(v.o1n1); break;
			}
		}
		else if (reg == 8) s.mode = (s.mode & ~mask) | (d & mask);
	}

	uint16_t read(int reg) {
		Voice &v = s.v[s.page & 0x1f];
		if (reg == 0x0d) return s.active;
		if (reg == 0x0f) return s.page;
		if (reg == 0x0e) { uint8_t r = s.irqv; s.irqv = 0x80; s.irq = false; return r; }
		if (s.page < 0x20) switch (reg) {
			case 0x0: return v.control | 0xf000;
			case 0x1: return v.freq >> 1;
			case 0x2: return v.start >> 18;
			case 0x3: return v.start >> 2;
			case 0x4: return v.end >> 18;
			case 0x5: return v.end >> 2;
			case 0x6: return v.k2;
			case 0x7: return v.k1;
			case 0x8: return v.lvol << 8;
			case 0x9: return v.rvol << 8;
			case 0xa: return v.accum >> 18;
			case 0xb: return v.accum >> 2;
			default: return 0;
		}
		if (s.page < 0x40) switch (reg) {
			case 0x0: return v.control | 0xf000;
			case 0x1: return v.o4n1;
			case 0x2: return v.o3n1;
			case 0x3: return v.o3n2;
			case 0x4: return v.o2n1;
			case 0x5: return v.o2n2;
			case 0x6: if (v.control & STOPMASK) v.o1n1 = bank[(v.control >> 2) & 1][v.accum >> 11]; return v.o1n1;
			default: return 0;
		}
		if (reg == 8) return s.mode | 0x7f8;
		if (reg == 9) return readPort ? readPort(user) & 0xffc0 : 0;
		return 0;
	}

private:
	static constexpr uint32_t MASK = 0x7fffffff;    // 20.9 address, kept as 20.11
	uint32_t vol[256];

	static int32_t lp(int32_t out, int32_t k, int32_t in) { return ((k >> 4) * (out - in) / 4096) + in; }
	static int32_t hp(int32_t out, int32_t k, int32_t in, int32_t prev) { return out - prev + ((k >> 4) * in) / 8192 + in / 2; }

	inline void voice(Voice &v, int32_t *dest) {
		const int16_t *rom = bank[(v.control >> 2) & 1];
		uint32_t a = v.accum & MASK;
		const int32_t f = a & 0x7ff;
		int32_t x = (rom[a >> 11] * (2048 - f) + rom[((a + 2048) & MASK) >> 11] * f) >> 11;
		const int32_t k1 = v.k1, k2 = v.k2;
		v.o1n1 = x = lp(x, k1, v.o1n1);
		v.o2n2 = v.o2n1;
		{ const int32_t p = v.o2n1; v.o2n1 = x = lp(x, k1, p); }
		const int32_t p3 = v.o3n1;
		switch ((v.control >> 10) & 3) {
			case 0:  x = hp(x, k2, p3, v.o2n2); v.o3n2 = p3; v.o3n1 = x; x = hp(x, k2, v.o4n1, v.o3n2); break;
			case 1:  x = lp(x, k1, p3);         v.o3n2 = p3; v.o3n1 = x; x = hp(x, k2, v.o4n1, v.o3n2); break;
			case 2:  x = lp(x, k2, p3);         v.o3n2 = p3; v.o3n1 = x; x = lp(x, k2, v.o4n1); break;
			default: x = lp(x, k1, p3);         v.o3n2 = p3; v.o3n1 = x; x = lp(x, k2, v.o4n1); break;
		}
		v.o4n1 = x;
		dest[0] += int32_t((int64_t(x) * vol[v.lvol]) >> 11);
		dest[1] += int32_t((int64_t(x) * vol[v.rvol]) >> 11);

		if (!(v.control & DIR)) {
			a = (a + v.freq) & MASK;
			if (a > v.end) {
				if (v.control & IRQE) v.control |= IRQ;
				switch (v.control & LOOPMASK) {
					case LPE: a = (v.start + (a - v.end)) & MASK; break;
					case LPE | BLE: a = (v.end - (a - v.end)) & MASK; v.control ^= DIR; break;
					default: v.control |= STOP0;
				}
			}
		} else {
			a = (a - v.freq) & MASK;
			if (a < v.start) {
				if (v.control & IRQE) v.control |= IRQ;
				switch (v.control & LOOPMASK) {
					case LPE: a = (v.end - (v.start - a)) & MASK; break;
					case LPE | BLE: a = (v.start + (v.start - a)) & MASK; v.control ^= DIR; break;
					default: v.control |= STOP0;
				}
			}
		}
		v.accum = a;
	}
};
