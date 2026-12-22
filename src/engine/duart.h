// license:BSD-3-Clause
// Behaviour after MAME's mc68681.cpp (Mariusz Wojcieszek, R. Belmont and others); byte-level rewrite for this project.
// MC68681 dual UART + timer. Time is counted in CPU cycles.
#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>

class Duart {
public:
	static constexpr int64_t NEVER = INT64_MAX;
	struct Host { virtual void duartTx(int ch, uint8_t b) = 0; virtual void duartOut(uint8_t v) = 0; virtual void duartIrq(bool on) = 0; };
	Host *host = nullptr;
	double cpuHz = 10e6, clockHz = 5e6;

	struct Chan {
		uint8_t mr1, mr2, mrPtr, sr, csr; bool rxOn, txOn, buffered; uint8_t txData, shift;
		int64_t rdyAt, doneAt; uint8_t fifo[3]; int n;
	};
	struct State { Chan c[2]; uint8_t acr, imr, isr, opcr, opr, ipcr, ivr, ip; uint16_t ctr; bool half, irq; int64_t timerAt; } s;

	void reset() {
		memset(&s, 0, sizeof s); s.ivr = 0x0f; s.timerAt = NEVER;
		for (auto &c : s.c) c.rdyAt = c.doneAt = NEVER;
		if (host) { host->duartIrq(false); host->duartOut(0xff); }
	}
	int64_t next() const { return std::min({ s.timerAt, s.c[0].rdyAt, s.c[0].doneAt, s.c[1].rdyAt, s.c[1].doneAt }); }

	void advance(int64_t now) {
		while (s.timerAt <= now) {
			if (s.acr & 0x40) {
				s.half = !s.half;
				if ((s.opcr & 0xc) == 4) { s.opr ^= 8; out(); }
				if (!s.half) setIsr(8, true);
				s.timerAt += ctCycles(std::max<int>(s.ctr, 1));
			} else {
				if ((s.opcr & 0xc) == 4) s.opr |= 8;
				setIsr(8, true);
				s.timerAt += ctCycles(0xffff);
			}
		}
		for (int i = 0; i < 2; i++) {
			Chan &c = s.c[i];
			if (c.rdyAt <= now) { c.rdyAt = NEVER; if (c.txOn && !c.buffered) { c.sr |= 4; refresh(i); } }
			while (c.doneAt <= now) {
				const int64_t t = c.doneAt; c.doneAt = NEVER;
				if ((c.mr2 & 0xc0) == 0x80) rx(i, c.shift, true); else host->duartTx(i, c.shift);
				if (c.buffered) { c.buffered = false; send(i, c.txData, t); c.rdyAt = NEVER; c.sr |= 4; }
				else if (c.txOn) c.sr |= 8;
				refresh(i);
			}
		}
	}

	bool canReceive(int ch) const { return s.c[ch].rxOn && s.c[ch].n < 3; }
	void receive(int ch, uint8_t b) { if ((s.c[ch].mr2 & 0xc0) != 0x80) rx(ch, b, false); }
	void setIp(int bit, bool on) {
		const uint8_t nip = on ? s.ip | (1 << bit) : s.ip & ~(1 << bit);
		if (nip != s.ip && bit < 4) {
			s.ipcr = (s.ipcr & 0xf0) | (nip & 0x0f) | (0x10 << bit);
			if (s.acr & (1 << bit)) setIsr(0x80, true);
		}
		s.ip = nip;
	}

	uint8_t read(int o, int64_t now) {
		advance(now);
		uint8_t v = 0;
		switch (o) {
			case 0: case 8: { Chan &c = s.c[o >> 3]; v = c.mrPtr ? c.mr2 : c.mr1; c.mrPtr = 1; return v; }
			case 1: case 9: return s.c[o >> 3].sr;
			case 3: case 11: {
				Chan &c = s.c[o >> 3];
				if (c.n) { v = c.fifo[0]; c.fifo[0] = c.fifo[1]; c.fifo[1] = c.fifo[2]; c.n--; }
				c.sr &= ~2; if (!c.n) c.sr &= ~1;
				refresh(o >> 3);
				return v;
			}
			case 4: v = s.ipcr; s.ipcr &= 0x0f; setIsr(0x80, false); return v;
			case 5: return s.isr;
			case 6: return count(now) >> 8;
			case 7: return count(now);
			case 10: return 0x61;
			case 12: return s.ivr;
			case 13: return s.ip | 0x80;
			case 14: if (s.acr & 0x40) s.half = false; s.timerAt = now + ctCycles(std::max<int>(s.ctr, 1)); return 0;
			case 15: if (!(s.acr & 0x40)) { s.timerAt = NEVER; if ((s.opcr & 0xc) == 4) s.opr &= ~8; } setIsr(8, false); return 0;
		}
		return 0xff;
	}

	void write(int o, uint8_t d, int64_t now) {
		advance(now);
		switch (o) {
			case 0: case 8: { Chan &c = s.c[o >> 3]; if (c.mrPtr) c.mr2 = d; else { c.mr1 = d; c.mrPtr = 1; } refresh(o >> 3); break; }
			case 1: case 9: s.c[o >> 3].csr = d; break;
			case 2: case 10: command(o >> 3, d); break;
			case 3: case 11: {
				Chan &c = s.c[o >> 3];
				if (!(c.sr & 4)) break;
				c.sr &= ~0x0c;
				if (c.doneAt != NEVER) { c.txData = d; c.buffered = true; } else send(o >> 3, d, now);
				refresh(o >> 3);
				break;
			}
			case 4: {
				const uint8_t old = s.acr; s.acr = d;
				if ((old ^ d) & 0x40) { if (d & 0x40) { s.half = false; s.timerAt = now + ctCycles(std::max<int>(s.ctr, 1)); } else s.timerAt = NEVER; }
				if ((s.ipcr >> 4) & d & 0x0f) setIsr(0x80, true);
				break;
			}
			case 5: s.imr = d; irq(); break;
			case 6: s.ctr = (s.ctr & 0xff) | (d << 8); break;
			case 7: s.ctr = (s.ctr & 0xff00) | d; break;
			case 12: s.ivr = d; break;
			case 13: s.opcr = d; break;
			case 14: s.opr |= d; out(); break;
			case 15: s.opr &= ~d; out(); break;
		}
	}
	int64_t byteCycles(int ch) const {
		static const int B0[] = { 50, 110, 134, 200, 300, 600, 1200, 1050, 2400, 4800, 7200, 9600, 38400, 0, 0, 0 };
		static const int B1[] = { 75, 110, 134, 150, 300, 600, 1200, 2000, 2400, 4800, 1800, 9600, 19200, 0, 0, 0 };
		const Chan &c = s.c[ch]; const int k = c.csr & 15;
		const double ext = ch ? 1e6 : 5e5;
		double baud = k == 14 ? ext / 16 : k == 15 ? ext : (s.acr & 0x80 ? B1 : B0)[k];
		if (baud <= 0) baud = 31250;
		const int bits = 1 + 5 + (c.mr1 & 3) + ((c.mr1 & 0x18) != 0x10) + (((c.mr2 >> 2) & 3) >= 2 ? 2 : 1);
		return int64_t(cpuHz * bits / baud);
	}

private:
	double ctRate() const {
		const int m = (s.acr >> 4) & 3;
		if (m == 3) return clockHz / 16;
		return clockHz;
	}
	int64_t ctCycles(int n) const { return std::max<int64_t>(1, int64_t(n * cpuHz / ctRate())); }
	uint16_t count(int64_t now) const { return s.timerAt == NEVER ? 0 : uint16_t(double(s.timerAt - now) * ctRate() / cpuHz); }
	void out() { host->duartOut(s.opr ^ 0xff); }
	void send(int ch, uint8_t b, int64_t t) {
		Chan &c = s.c[ch]; const int64_t len = byteCycles(ch);
		c.shift = b; c.doneAt = t + len; c.rdyAt = t + len / 10;
	}
	void rx(int ch, uint8_t b, bool loop) {
		Chan &c = s.c[ch];
		if (!c.rxOn && !loop) return;
		if (c.n == 3) { c.sr |= 0x10; c.fifo[2] = b; } else c.fifo[c.n++] = b;
		c.sr |= 1; if (c.n == 3) c.sr |= 2;
		refresh(ch);
	}
	void command(int ch, uint8_t d) {
		Chan &c = s.c[ch];
		switch ((d >> 4) & 7) {
			case 1: c.mrPtr = 0; break;
			case 2: c.rxOn = false; c.sr &= 0x0c; c.n = 0; break;
			case 3: c.sr &= ~0x0c; c.buffered = c.txOn = false; c.rdyAt = c.doneAt = NEVER; break;
			case 4: c.sr &= 0x0f; break;
			case 5: setIsr(ch ? 0x40 : 0x04, false); break;
		}
		if (d & 1) c.rxOn = true;
		if (d & 2) { c.rxOn = false; c.sr &= ~1; }
		if ((d & 4) && !c.txOn) { c.sr |= 0x0c; c.buffered = false; c.txOn = true; }
		if (d & 8) { c.sr &= ~0x0c; c.buffered = c.txOn = false; }
		refresh(ch);
	}
	void refresh(int ch) {
		const Chan &c = s.c[ch]; const int sh = ch ? 4 : 0;
		uint8_t v = s.isr & ~(3 << sh);
		if (c.sr & 4) v |= 1 << sh;
		if (c.sr & (c.mr1 & 0x40 ? 2 : 1)) v |= 2 << sh;
		s.isr = v; irq();
	}
	void setIsr(uint8_t m, bool on) { s.isr = on ? s.isr | m : s.isr & ~m; irq(); }
	void irq() { const bool on = s.isr & s.imr; if (on != s.irq) { s.irq = on; host->duartIrq(on); } }
};
