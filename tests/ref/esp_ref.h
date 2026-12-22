// license:BSD-3-Clause
// copyright-holders:Christian Brunschen (MAME es5510.cpp); framework-free port for this project
// Ensoniq ES5510 "ESP" effects DSP: 160 x 48-bit microinstructions run once per sample.
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

class EspRef {
public:
	int16_t ser[8] = { 0 };    // 0L 0R 1L 1R 2L 2R 3L 3R

	EspRef() : dram(1 << 20) { reset(); }
	void reset() {
		std::fill(dram.begin(), dram.end(), 0);
		memset(ser, 0, sizeof ser); memset(gpr, 0, sizeof gpr); memset(instr, 0, sizeof instr);
		memset(&r, 0, sizeof r);
		r.memsiz = 0xffffff; r.memincrement = 0x1000000; r.memshift = 24; r.mulshift = 2; r.hostControl = 4;
	}

	uint8_t hostRead(int o) const {
		switch (o) {
			case 0: case 1: case 2: return r.gprLatch >> (16 - 8 * o);
			case 3: case 4: case 5: case 6: case 7: case 8: return r.instrLatch >> (40 - 8 * (o - 3));
			case 0x09: return r.dilLatch >> 16;
			case 0x0a: return r.dilLatch >> 8;
			case 0x0c: return r.dolLatch >> 16;
			case 0x0d: return r.dolLatch >> 8;
			case 0x0e: return 0xff;
			case 0x0f: return r.dadrLatch >> 16;
			case 0x10: return r.dadrLatch >> 8;
			case 0x11: return r.dadrLatch;
			case 0x16: return 0x27;
		}
		return 0;    // 0x12 (host control) too: always "access OK"
	}

	void hostWrite(int o, uint8_t d) {
		const auto put24 = [&](uint32_t &l, int sh) { l = (l & ~(0xffu << sh)) | (uint32_t(d) << sh); };
		if (o < 3) { put24(r.gprLatch, 16 - 8 * o); return; }
		if (o < 9) { const int sh = 40 - 8 * (o - 3); r.instrLatch = (r.instrLatch & ~(0xffULL << sh)) | (uint64_t(d) << sh); return; }
		switch (o) {
			case 0x0c: case 0x0d: case 0x0e: put24(r.dolLatch, 16 - 8 * (o - 0x0c)); break;
			case 0x0f: {
				put24(r.dadrLatch, 16);
				const int32_t a = (int32_t(r.dadrLatch) & r.memmask) >> r.memshift;
				if (r.ramSel) r.dilLatch = uint32_t(uint16_t(dram[a & 0xfffff])) << 8;
				else dram[a & 0xfffff] = r.dolLatch >> 8;
				break;
			}
			case 0x10: put24(r.dadrLatch, 8); break;
			case 0x11: put24(r.dadrLatch, 0); break;
			case 0x12: if ((d & 2) && r.halted) std::fill(dram.begin(), dram.end(), 0); break;
			case 0x14: r.ramSel = d & 0x80; break;
			case 0x80:
				if (d < 0xa0) r.instrLatch = instr[d];
				if (d < 0xc0) r.gprLatch = gpr[d] & 0xffffff;
				else if (d >= 0xea) r.gprLatch = readReg(d) & 0xffffff;
				break;
			case 0xa0: writeReg(d, r.gprLatch); break;
			case 0xc0: if (d < 0xa0) instr[d] = r.instrLatch; break;
			case 0xe0: if (d < 0xa0) instr[d] = r.instrLatch; writeReg(d, r.gprLatch); break;
		}
	}

	// run the program once, start to END
	void run() {
		r.halted = false; r.pc = 0;
		for (int n = 0; n < 256 && !r.halted; n++) step();
		r.halted = true;
	}

private:
	enum : uint8_t { N = 0x80, C = 0x40, V = 0x20, LT = 0x10, Z = 8, NOT = 4, FLAGS = 0xf8 };
	enum { REG = 1, DLY = 2, BOTH = 3 };
	struct Ram { int32_t addr; uint8_t cycle; bool io; };    // cycle: 0 read, 1 write, 2 dump
	struct Alu { uint8_t a, b, op, dst; bool ccr, write; int32_t av, bv; };
	struct Mac { uint8_t c, d, dst; bool acc, write; int32_t cv, dv; };

	std::vector<int16_t> dram;
	int32_t gpr[256];
	uint64_t instr[256];
	struct {
		int64_t machl; int32_t memsiz, memmask, memincrement, memshift, dlength, abase, bbase, dbase, sigreg, mulshift;
		uint32_t dolLatch, dilLatch, dadrLatch, gprLatch; uint64_t instrLatch;
		Alu alu; Mac mac; Ram ram, ramP, ramPP;
		int16_t dil, dol[2]; int dolCount;
		uint8_t ccr, cmr, pc, ramSel, hostControl; bool macOverflow, halted;
	} r;

	static int32_t sext24(int32_t v) { return int32_t(uint32_t(v) << 8) >> 8; }
	static int64_t sext48(int64_t v) { return int64_t(uint64_t(v) << 16) >> 16; }
	static uint8_t flag(uint8_t f, uint8_t bit, bool on) { return on ? f | bit : f & ~bit; }

	int32_t readReg(uint8_t n) const {
		if (n < 0xc0) return gpr[n];
		switch (n) {
			case 234: return ser[1] * 256; case 235: return ser[0] * 256;
			case 236: return ser[3] * 256; case 237: return ser[2] * 256;
			case 238: return ser[5] * 256; case 239: return ser[4] * 256;
			case 240: return ser[7] * 256; case 241: return ser[6] * 256;
			case 242: return r.macOverflow ? (r.machl < 0 ? 0 : 0xffffff) : int32_t(r.machl & 0xffffff);
			case 243: return r.macOverflow ? (r.machl < 0 ? 0x800000 : 0x7fffff) : int32_t((r.machl >> 24) & 0xffffff);
			case 244: return r.dil * 256;
			case 245: return r.dlength; case 246: return r.abase; case 247: return r.bbase; case 248: return r.dbase;
			case 249: return r.sigreg;
			case 250: return int8_t(r.ccr) * 65536; case 251: return int8_t(r.cmr) * 65536;
			case 252: return 0xffffff; case 253: return 0x800000; case 254: return 0x7fffff;
		}
		return 0;
	}
	void writeReg(uint8_t n, int32_t v) {
		v &= 0xffffff;
		if (n < 0xc0) { gpr[n] = v; return; }
		switch (n) {
			case 234: ser[1] = v >> 8; break; case 235: ser[0] = v >> 8; break;
			case 236: ser[3] = v >> 8; break; case 237: ser[2] = v >> 8; break;
			case 238: ser[5] = v >> 8; break; case 239: ser[4] = v >> 8; break;
			case 240: ser[7] = v >> 8; break; case 241: ser[6] = v >> 8; break;
			case 242: r.machl = sext48((r.machl & (0xffffffLL << 24)) | v); break;
			case 243: r.machl = sext48((r.machl & 0xffffffLL) | (int64_t(v) << 24)); r.macOverflow = false; break;
			case 244:
				r.memshift = 0;
				for (int32_t x = v; x & 1; x >>= 1) r.memshift++;
				r.memsiz = 0xffffff >> (24 - r.memshift);
				r.memmask = 0xffffff & ~r.memsiz;
				r.memincrement = 1 << r.memshift;
				r.dbase &= r.memmask;
				break;
			case 245: r.dlength = v; break; case 246: r.abase = v; break; case 247: r.bbase = v; break; case 248: r.dbase = v; break;
			case 249: r.sigreg = v; r.mulshift = (v >> 22) & 1 ? 1 : 2; break;
			case 250: r.ccr = (v >> 16) & FLAGS; break;
			case 251: r.cmr = (v >> 16) & (FLAGS | NOT); break;
		}
	}
	void toDol(int32_t v) {
		const int16_t d = v >> 8;
		if (r.dolCount >= 2) { r.dol[0] = r.dol[1]; r.dol[1] = d; } else r.dol[r.dolCount++] = d;
	}

	static int32_t add(int32_t a, int32_t b, uint8_t &f) {
		const int32_t as = a & 0x800000, bs = b & 0x800000, res = a + b, rs = res & 0x800000;
		const bool ov = as == bs && as != rs, neg = rs != 0;
		f = (f & ~(C | N | Z | V | LT)) | (res & 0x1000000 ? C : 0) | (neg ? N : 0) | ((res & 0xffffff) == 0 ? Z : 0) | (ov ? V : 0) | (ov != neg ? LT : 0);
		return res & 0xffffff;
	}
	static int32_t sat(int32_t v, uint8_t &f, bool neg) {
		if (!(f & V)) return v;
		f = flag(f, N, neg) & ~Z;
		return neg ? 0x800000 : 0x7fffff;
	}
	static int32_t neg(int32_t v) { return ((v ^ 0xffffff) + 1) & 0xffffff; }
	static int32_t asl(int32_t v, int sh, uint8_t &f) {
		const int32_t s = v & 0xffffff; const int64_t x = int64_t(sext24(s)) * (1 << sh);
		const bool ov = x > 0x7fffff || x < -0x800000;
		const int32_t res = ov ? (x < 0 ? 0x800000 : 0x7fffff) : int32_t(x) & 0xffffff;
		f = flag(f, C, (s >> (24 - sh)) & 1); f = flag(f, V, ov); f = flag(f, N, res & 0x800000); f = flag(f, Z, res == 0);
		return res;
	}
	static int32_t aluOp(uint8_t op, int32_t a, int32_t b, uint8_t &f) {
		const auto nz = [&](int32_t v) { f = flag(f, N, v & 0x800000); f = flag(f, Z, v == 0); return v; };
		switch (op) {
			case 0: return sat(add(a, b, f), f, a & 0x800000);
			case 1: return sat(add(a, neg(b), f), f, a & 0x800000);
			case 2: return add(a, b, f);
			case 3: return add(a, neg(b), f);
			case 4: add(a, neg(b), f); return a;
			case 5: return nz(a & b);
			case 6: return nz(a | b);
			case 7: return nz(a ^ b);
			case 8: { const bool m = b & 0x800000; f = flag(f & ~N, C, m); const int32_t x = m ? 0xffffff ^ b : b; f = flag(f, Z, (x & 0xffffff) == 0); return x; }
			case 9: return b;
			case 10: return asl(b, 2, f);
			case 11: return asl(b, 8, f);
			case 12: f = flag(f & ~N, C, b & 0x800000); return int32_t(uint32_t(b) << 15) & 0x7fffff;
			case 13: return add(0x7fffff, neg(b), f);
			case 14: f = flag(f, N, b & 0x800000); f = flag(f, C, b & 1); return (b >> 1) | (b & 0x800000);
		}
		return 0;
	}

	void step() {
		// alu src, alu dst, mac src, mac dst for each operand-select code
		static constexpr uint8_t SEL[16][4] = {
			{ REG, REG, REG, REG }, { REG, REG, REG, DLY }, { REG, REG, REG, BOTH }, { REG, REG, DLY, REG },
			{ REG, REG, DLY, BOTH }, { REG, DLY, REG, REG }, { REG, DLY, DLY, REG }, { REG, BOTH, REG, REG },
			{ REG, BOTH, DLY, REG }, { DLY, REG, REG, REG }, { DLY, REG, REG, DLY }, { DLY, REG, REG, BOTH },
			{ DLY, REG, DLY, REG }, { DLY, REG, DLY, BOTH }, { DLY, BOTH, REG, REG }, { DLY, BOTH, DLY, REG } };
		enum { DELAY, TABA, TABB, IO };
		static constexpr uint8_t RC[8][2] = { { 0, DELAY }, { 1, DELAY }, { 0, TABA }, { 1, TABA }, { 0, TABB }, { 2, DELAY }, { 0, IO }, { 1, IO } };

		const uint8_t pc = r.pc;
		const uint64_t w = instr[pc];
		r.ramPP = r.ramP; r.ramP = r.ram;
		if (r.ramPP.cycle != 1) r.dil = r.ramPP.io ? 0 : dram[r.ramPP.addr & 0xfffff];

		const uint8_t *rc = RC[(w >> 3) & 7];
		r.ram.cycle = rc[0]; r.ram.io = rc[1] == IO;
		const int32_t off = pc < 0xc0 ? gpr[pc] : 0;
		switch (rc[1]) {
			case DELAY: r.ram.addr = (((r.dbase + off) % (r.dlength + r.memincrement)) & r.memmask) >> r.memshift; break;
			case TABA: r.ram.addr = ((r.abase + off) & r.memmask) >> r.memshift; break;
			case TABB: r.ram.addr = ((r.bbase + off) & r.memmask) >> r.memshift; break;
			case IO: r.ram.addr = off & 0xfffff0; break;
		}

		const uint8_t *sel = SEL[(w >> 8) & 15];
		const bool skippable = w & 0x80;
		bool skip = false;
		if (skippable) { skip = (r.ccr & r.cmr & FLAGS) != 0; if (r.cmr & NOT) skip = !skip; }

		if (r.mac.write) {    // multiplier result of N-1
			int64_t res = (int64_t(sext24(r.mac.cv)) * sext24(r.mac.dv)) * (1 << r.mulshift);
			if (r.mac.acc) res += r.machl;
			r.macOverflow = res < -(1LL << 47) || res >= (1LL << 47);
			r.machl = res;
			const int32_t t = r.macOverflow ? (res < 0 ? 0x800000 : 0x7fffff) : int32_t((res & 0xffffff000000LL) >> 24);
			if (r.mac.dst & REG) writeReg(r.mac.c, t);
			if (r.mac.dst & DLY) toDol(t);
		}
		r.mac.c = w >> 32; r.mac.d = w >> 40; r.mac.dst = sel[3]; r.mac.acc = (w >> 6) & 1; r.mac.write = !skip;
		r.mac.cv = sel[2] == REG ? readReg(r.mac.c) : r.dil * 256;
		r.mac.dv = readReg(r.mac.d);

		if (r.alu.write) {    // ALU result of N-1
			uint8_t f = r.ccr;
			const int32_t res = aluOp(r.alu.op, r.alu.av, r.alu.bv, f);
			if (r.alu.op != 4) {
				if (r.alu.dst & REG) writeReg(r.alu.a, res);
				if (r.alu.dst & DLY) toDol(res);
			}
			if (r.alu.ccr) r.ccr = f;
		}
		r.alu.a = w >> 16; r.alu.b = w >> 24; r.alu.op = (w >> 12) & 15; r.alu.dst = sel[1];
		r.alu.write = !skip || r.alu.op == 4;
		r.alu.ccr = !skippable || r.alu.op == 4;
		if (r.alu.op == 15) {
			r.halted = true;
			r.dbase -= r.memincrement;
			if (r.dbase < 0) r.dbase = r.dlength;
		} else if (r.alu.op >= 8) r.alu.bv = sel[0] == REG ? readReg(r.alu.b) : r.dil * 256;
		else { r.alu.av = sel[0] == REG ? readReg(r.alu.a) : r.dil * 256; r.alu.bv = readReg(r.alu.b); }

		if (r.ramP.cycle != 0) {
			if (r.ramP.cycle == 1 && !r.ramP.io) dram[r.ramP.addr & 0xfffff] = r.dol[0];
			r.dol[0] = r.dol[1];
			if (r.dolCount > 0) r.dolCount--;
		}
		r.pc++;
	}
};
