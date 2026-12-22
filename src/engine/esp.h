// license:BSD-3-Clause
// copyright-holders:Christian Brunschen (MAME es5510.cpp); framework-free, pre-decoded port for this project
// Ensoniq ES5510 "ESP" effects DSP: 160 x 48-bit microinstructions run once per sample.
// tests/ref/esp_ref.h is the plain port; tests/esp_test.cpp holds this one to it bit for bit.
#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <vector>

class Esp {
public:
	int16_t ser(int i) const { return regs[SER[i]] >> 8; }    // 0L 0R 1L 1R 2L 2R 3L 3R
	void setSer(int i, int16_t v) { regs[SER[i]] = v * 256; }

	Esp() : dram(1 << 20) { reset(); }
	void reset() {
		std::fill(dram.begin(), dram.end(), 0);
		memset(regs, 0, sizeof regs); memset(instr, 0, sizeof instr); r = Hot(); dolLatch = dilLatch = dadrLatch = gprLatch = 0; instrLatch = 0; ramSel = ran = false; memset(&last, 0, sizeof last);
		regs[252] = 0xffffff; regs[253] = 0x800000; regs[254] = 0x7fffff;
		r.memincrement = 0x1000000; r.memshift = 24; r.mulshift = 2;
		dirty = true;
	}

	// Snapshot: everything but the delay memory (2 MB), so only a sounding echo is lost.
	template<class A> void visit(A &a) { a(regs); a(instr); a(r); a(last); a(dolLatch); a(dilLatch); a(dadrLatch); a(gprLatch); a(instrLatch); a(ramSel); a(ran); }
	void clearRam() { std::fill(dram.begin(), dram.end(), 0); }
	void restored() { clearRam(); dirty = true; r.memshift &= 31; }

	uint8_t hostRead(int o) const {
		switch (o) {
			case 0: case 1: case 2: return gprLatch >> (16 - 8 * o);
			case 3: case 4: case 5: case 6: case 7: case 8: return instrLatch >> (40 - 8 * (o - 3));
			case 0x09: return dilLatch >> 16;
			case 0x0a: return dilLatch >> 8;
			case 0x0c: return dolLatch >> 16;
			case 0x0d: return dolLatch >> 8;
			case 0x0e: return 0xff;
			case 0x0f: return dadrLatch >> 16;
			case 0x10: return dadrLatch >> 8;
			case 0x11: return dadrLatch;
			case 0x16: return 0x27;
		}
		return 0;
	}
	void hostWrite(int o, uint8_t d) {
		const auto put24 = [&](uint32_t &l, int sh) { l = (l & ~(0xffu << sh)) | (uint32_t(d) << sh); };
		if (o < 3) { put24(gprLatch, 16 - 8 * o); return; }
		if (o < 9) { const int sh = 40 - 8 * (o - 3); instrLatch = (instrLatch & ~(0xffULL << sh)) | (uint64_t(d) << sh); return; }
		switch (o) {
			case 0x0c: case 0x0d: case 0x0e: put24(dolLatch, 16 - 8 * (o - 0x0c)); break;
			case 0x0f: {
				put24(dadrLatch, 16);
				const int32_t a = (int32_t(dadrLatch) & r.memmask) >> r.memshift;
				if (ramSel) dilLatch = uint32_t(uint16_t(dram[a & 0xfffff])) << 8;
				else dram[a & 0xfffff] = dolLatch >> 8;
				break;
			}
			case 0x10: put24(dadrLatch, 8); break;
			case 0x11: put24(dadrLatch, 0); break;
			case 0x12: if ((d & 2) && ran) std::fill(dram.begin(), dram.end(), 0); break;
			case 0x14: ramSel = d & 0x80; break;
			case 0x80:
				if (d < 0xa0) instrLatch = instr[d];
				if (d < 0xc0) gprLatch = regs[d];
				else if (d >= 0xea) gprLatch = read(d) & 0xffffff;
				break;
			case 0xa0: write(d, gprLatch); break;
			case 0xc0: setInstr(d); break;
			case 0xe0: setInstr(d); write(d, gprLatch); break;
		}
	}

	// run the program once, start to END
	void run() {
		if (dirty) decode();
		ran = true;
		const Op *prev = &last;
		int16_t *const ram = dram.data();
		Hot q = r;    // a local copy the compiler can keep in registers
		const auto rd = [&](uint8_t n, bool slow) -> int32_t { return slow ? special(q, n) : regs[n]; };
		const auto wr = [&](uint8_t n, uint8_t kind, int32_t v) {
			if (kind == GPR) regs[n] = v & 0xffffff;
			else if (kind == SERIAL) regs[n] = int16_t(v >> 8) * 256;
			else setSpecial(q, n, v & 0xffffff);
		};
		const auto dol = [&](int32_t v) {
			const int16_t d = v >> 8;
			if (q.dolCount >= 2) { q.dol0 = q.dol1; q.dol1 = d; } else if (q.dolCount++) q.dol1 = d; else q.dol0 = d;
		};
		for (int pc = 0; pc < 256; pc++) {
			const Op &op = ops[pc];
			if (q.k2 != WR) regs[244] = q.dil = q.k2 == RDIO ? 0 : ram[q.addr2 & 0xfffff] * 256;

			const int32_t off = pc < 0xc0 ? regs[pc] : 0;
			int32_t a0;
			if (op.ramBase == DELAY) {
				const int32_t len = regs[245] + q.memincrement; a0 = regs[248] + off;
				if (a0 >= len) { a0 -= len; if (a0 >= len) a0 %= len; }
				a0 = (a0 & q.memmask) >> q.memshift;
			} else a0 = op.ramBase == IO ? 0 : ((regs[op.ramBase == TABA ? 246 : 247] + off) & q.memmask) >> q.memshift;
			const bool skip = op.skippable && ((q.ccr & q.cmr & FLAGS) != 0) != ((q.cmr & NOT) != 0);

			if (q.macWrite) {    // multiplier result of N-1
				if (prev->macNop) { if (!prev->acc) q.machl = 0; q.macOverflow = uint64_t(q.machl + (1LL << 47)) >> 48; }
				else {
					int64_t res = int64_t(q.mc) * q.md;
					res = q.mulshift == 2 ? res * 4 : res * 2;
					if (prev->acc) res += q.machl;
					q.macOverflow = uint64_t(res + (1LL << 47)) >> 48;
					q.machl = res;
					if (prev->macDst) {
						const int32_t t = q.macOverflow ? (res < 0 ? 0x800000 : 0x7fffff) : int32_t(res >> 24) & 0xffffff;
						if (prev->macDst & REG) wr(prev->c, prev->cKind, t);
						if (prev->macDst & DLY) dol(t);
					}
				}
			}
			if (!op.macNop) {
				q.mc = op.macDil ? q.dil : sext24(rd(op.c, op.cSlow));
				q.md = sext24(rd(op.d, op.dSlow));
			}
			q.macWrite = !skip;

			if (q.aluWrite && !prev->aluNop) {    // ALU result of N-1
				uint8_t f = q.ccr;
				const int32_t res = prev->alu == 9 ? q.bv : prev->flags ? alu<true>(prev->alu, q.av, q.bv, f) : alu<false>(prev->alu, q.av, q.bv, f);
				if (prev->aluDst & REG) wr(prev->a, prev->aKind, res);
				if (prev->aluDst & DLY) dol(res);
				if (prev->flags) q.ccr = f;
			}
			q.aluWrite = !skip || op.alu == 4;
			const bool end = op.alu == 15;
			if (end) {
				regs[248] -= q.memincrement;
				if (regs[248] < 0) regs[248] = regs[245];
			} else if (op.alu >= 8) q.bv = op.aluDil ? q.dil : rd(op.b, op.bSlow);
			else {
				q.av = op.aluDil ? q.dil : rd(op.a, op.aSlow);
				q.bv = rd(op.b, op.bSlow);
			}

			if (q.k1 != RD && q.k1 != RDIO) {
				if (q.k1 == WR && !q.io1) ram[q.addr1 & 0xfffff] = q.dol0;
				q.dol0 = q.dol1;
				if (q.dolCount > 0) q.dolCount--;
			}
			q.k2 = q.k1; q.addr2 = q.addr1; q.k1 = op.ramKind; q.io1 = op.ramBase == IO; q.addr1 = a0;
			prev = &op;
			if (end) break;
		}
		r = q;
		if (prev != &last) last = *prev;
	}

private:
	enum : uint8_t { N = 0x80, C = 0x40, V = 0x20, LT = 0x10, Z = 8, NOT = 4, FLAGS = 0xf8 };
	enum : uint8_t { REG = 1, DLY = 2, BOTH = 3 };
	enum : uint8_t { RD = 0, WR = 1, DUMP = 2, RDIO = 3 };
	enum : uint8_t { GPR, SERIAL, SPECIAL };
	enum : uint8_t { DELAY, TABA, TABB, IO };
	static constexpr uint8_t SER[8] = { 235, 234, 237, 236, 239, 238, 241, 240 };
	struct Op {
		uint8_t a, b, c, d, alu, aluDst, macDst, ramKind, ramBase, aKind, cKind;
		bool skippable, flags, acc, macDil, aluDil, aSlow, bSlow, cSlow, dSlow, macNop, aluNop;
	};
	// r.. members are only touched here; regs[] mirrors every register that can be read without work (sign-extended where MAME does)
	int32_t regs[256];
	Op ops[256], last;
	struct Hot {
		int64_t machl; int32_t mc, md, av, bv, memmask, memincrement, memshift, mulshift, dil, addr1, addr2, dolCount;
		int16_t dol0, dol1; uint8_t ccr, cmr, k1, k2; bool io1, macOverflow, macWrite, aluWrite;
	} r;
	uint32_t dolLatch, dilLatch, dadrLatch, gprLatch; uint64_t instrLatch; bool ramSel, ran;
	bool dirty = true;
	uint64_t instr[256];
	std::vector<int16_t> dram;

	static int32_t sext24(int32_t v) { return int32_t(uint32_t(v) << 8) >> 8; }
	static int64_t sext48(int64_t v) { return int64_t(uint64_t(v) << 16) >> 16; }
	static uint8_t flag(uint8_t f, uint8_t bit, bool on) { return on ? f | bit : f & ~bit; }
	void setInstr(uint8_t d) { if (d < 0xa0 && instr[d] != instrLatch) { instr[d] = instrLatch; dirty = true; } }

	void decode() {
		// alu source is DIL, alu dst, mac source is DIL, mac dst for each operand-select code
		static constexpr uint8_t SEL[16][4] = {
			{ 0, REG, 0, REG }, { 0, REG, 0, DLY }, { 0, REG, 0, BOTH }, { 0, REG, 1, REG }, { 0, REG, 1, BOTH }, { 0, DLY, 0, REG },
			{ 0, DLY, 1, REG }, { 0, BOTH, 0, REG }, { 0, BOTH, 1, REG }, { 1, REG, 0, REG }, { 1, REG, 0, DLY }, { 1, REG, 0, BOTH },
			{ 1, REG, 1, REG }, { 1, REG, 1, BOTH }, { 1, BOTH, 0, REG }, { 1, BOTH, 1, REG } };
		static constexpr uint8_t RC[8][2] = { { RD, DELAY }, { WR, DELAY }, { RD, TABA }, { WR, TABA }, { RD, TABB }, { DUMP, DELAY }, { RD, IO }, { WR, IO } };
		const auto slow = [](uint8_t n) { return n == 242 || n == 243 || n == 250; };
		const auto kind = [](uint8_t n) -> uint8_t { return n < 0xc0 ? GPR : n >= 234 && n <= 241 ? SERIAL : SPECIAL; };
		const auto readOnly = [](uint8_t n) { return (n >= 0xc0 && n < 234) || n >= 252; };
		for (int i = 0; i < 256; i++) {
			const uint64_t w = instr[i]; Op &o = ops[i]; const uint8_t *s = SEL[(w >> 8) & 15], *rc = RC[(w >> 3) & 7];
			o.a = w >> 16; o.b = w >> 24; o.c = w >> 32; o.d = w >> 40; o.alu = (w >> 12) & 15;
			o.aluDil = s[0]; o.aluDst = o.alu == 4 ? 0 : s[1]; o.macDil = s[2]; o.macDst = s[3];
			if (readOnly(o.a)) o.aluDst &= ~REG;
			if (o.a == 250 && (!(w & 0x80) || o.alu == 4)) o.aluDst &= ~REG;    // the flag update that follows undoes a write to the CCR
			if (readOnly(o.c)) o.macDst &= ~REG;
			o.acc = (w >> 6) & 1; o.skippable = w & 0x80; o.flags = (!o.skippable || o.alu == 4) && o.alu != 9 && o.alu != 15;
			o.ramKind = rc[1] == IO && rc[0] == RD ? uint8_t(RDIO) : rc[0]; o.ramBase = rc[1];
			o.aKind = kind(o.a); o.cKind = kind(o.c);
			o.macNop = o.c == 255 && o.d == 255 && !o.macDil && !o.macDst;
			o.aSlow = slow(o.a); o.bSlow = slow(o.b); o.cSlow = slow(o.c); o.dSlow = slow(o.d);
		}
		// Condition codes nobody reads before the next full overwrite need no work. Anything alive at END is kept.
		// ALU i commits in step i+1: after that step's skip test and multiplier reads, before its ALU reads.
		bool live = true;    // is the CCR read after the commit made in step i+1?
		int endAt = 0; while (endAt < 255 && ops[endAt].alu != 15) endAt++;
		for (int i = endAt; i >= 0; i--) {
			Op &o = ops[i];
			if (i < endAt && (ops[i + 1].aSlow || ops[i + 1].bSlow)) live = true;
			const bool sets = o.flags && o.alu != 9, full = o.alu <= 4 || o.alu == 13;
			o.flags = sets && live;
			if (sets && full) live = false;
			if (i < endAt && (ops[i + 1].skippable || ops[i + 1].cSlow || ops[i + 1].dSlow)) live = true;
		}
		for (Op &o : ops) o.aluNop = o.alu != 15 && !o.aluDst && !o.flags;
		dirty = false;
	}

	static inline __attribute__((always_inline)) int32_t special(const Hot &q, uint8_t n) {    // 242, 243 or 250
		if (n == 250) return int8_t(q.ccr) * 65536;
		if (n == 243) return q.macOverflow ? (q.machl < 0 ? 0x800000 : 0x7fffff) : int32_t(q.machl >> 24) & 0xffffff;
		return q.macOverflow ? (q.machl < 0 ? 0 : 0xffffff) : int32_t(q.machl) & 0xffffff;
	}
	int32_t read(uint8_t n) const { return n == 242 || n == 243 || n == 250 ? special(r, n) : regs[n]; }
	inline void write(uint8_t n, int32_t v) { if (n < 0xc0) regs[n] = v & 0xffffff; else setSpecial(r, n, v & 0xffffff); }
	inline __attribute__((always_inline)) void setSpecial(Hot &q, uint8_t n, int32_t v) {
		switch (n) {
			case 234: case 235: case 236: case 237: case 238: case 239: case 240: case 241: regs[n] = int16_t(v >> 8) * 256; break;
			case 242: q.machl = sext48((q.machl & (0xffffffLL << 24)) | v); break;
			case 243: q.machl = sext48((q.machl & 0xffffffLL) | (int64_t(v) << 24)); q.macOverflow = false; break;
			case 244:
				q.memshift = 0;
				for (int32_t x = v; x & 1; x >>= 1) q.memshift++;
				q.memmask = 0xffffff & ~(0xffffff >> (24 - q.memshift));
				q.memincrement = 1 << q.memshift;
				regs[248] &= q.memmask;
				break;
			case 245: case 246: case 247: case 248: regs[n] = v; break;
			case 249: regs[n] = v; q.mulshift = (v >> 22) & 1 ? 1 : 2; break;
			case 250: q.ccr = (v >> 16) & FLAGS; break;
			case 251: q.cmr = (v >> 16) & (FLAGS | NOT); regs[n] = int8_t(q.cmr) * 65536; break;
		}
	}

	template<bool F> static inline int32_t add(int32_t a, int32_t b, uint8_t &f) {
		if (!F) return (a + b) & 0xffffff;
		const uint32_t res = uint32_t(a) + uint32_t(b);
		const uint32_t ov = (~(a ^ b) & (a ^ res)) >> 23 & 1, ng = res >> 23 & 1;
		f = (f & NOT) | ng << 7 | (res >> 24 & 1) << 6 | ov << 5 | (ov ^ ng) << 4 | uint32_t((res & 0xffffff) == 0) << 3;
		return res & 0xffffff;
	}
	template<bool F> static inline int32_t addSat(int32_t a, int32_t b, uint8_t &f) {
		if (F) return sat(add<true>(a, b, f), f, a & 0x800000);
		const int32_t x = a + b;
		return (~(a ^ b) & (a ^ x)) & 0x800000 ? (a & 0x800000 ? 0x800000 : 0x7fffff) : x & 0xffffff;
	}
	static int32_t sat(int32_t v, uint8_t &f, bool ng) {
		if (!(f & V)) return v;
		f = flag(f, N, ng) & ~Z;
		return ng ? 0x800000 : 0x7fffff;
	}
	static int32_t neg(int32_t v) { return ((v ^ 0xffffff) + 1) & 0xffffff; }
	static int32_t asl(int32_t v, int sh, uint8_t &f) {
		const int32_t s = v & 0xffffff; const int64_t x = int64_t(sext24(s)) * (1 << sh);
		const bool ov = x > 0x7fffff || x < -0x800000;
		const int32_t res = ov ? (x < 0 ? 0x800000 : 0x7fffff) : int32_t(x) & 0xffffff;
		f = flag(f, C, (s >> (24 - sh)) & 1); f = flag(f, V, ov); f = flag(f, N, res & 0x800000); f = flag(f, Z, res == 0);
		return res;
	}
	template<bool F> static inline int32_t alu(uint8_t op, int32_t a, int32_t b, uint8_t &f) {
		const auto nz = [&](int32_t v) { f = flag(f, N, v & 0x800000); f = flag(f, Z, v == 0); return v; };
		switch (op) {
			case 0: return addSat<F>(a, b, f);
			case 1: return addSat<F>(a, neg(b), f);
			case 2: return add<F>(a, b, f);
			case 3: return add<F>(a, neg(b), f);
			case 4: add<F>(a, neg(b), f); return a;
			case 5: return nz(a & b);
			case 6: return nz(a | b);
			case 7: return nz(a ^ b);
			case 8: { const bool m = b & 0x800000; f = flag(f & ~N, C, m); const int32_t x = m ? 0xffffff ^ b : b; f = flag(f, Z, (x & 0xffffff) == 0); return x; }
			case 9: return b;
			case 10: return asl(b, 2, f);
			case 11: return asl(b, 8, f);
			case 12: f = flag(f & ~N, C, b & 0x800000); return int32_t(uint32_t(b) << 15) & 0x7fffff;
			case 13: return add<F>(0x7fffff, neg(b), f);
			case 14: f = flag(f, N, b & 0x800000); f = flag(f, C, b & 1); return (b >> 1) | (b & 0x800000);
		}
		return 0;
	}
};
