// license:BSD-3-Clause
// copyright-holders:R. Belmont, Parduz (MAME esqpanel.cpp, esqvfd.cpp); framework-free port for this project
// VFX family front panel: 2x40 display, 16 lights, 64 buttons, over a 62500 baud serial link.
#pragma once
#include <cstdint>
#include <cstring>
#include "fifo.h"

class Panel {
public:
	enum { UNDERLINE = 1, BLINK = 2 };
	char text[2][41]; uint8_t attr[2][40]; uint8_t light[64]; uint32_t revision = 0;
	Fifo<256> tx;    // to the main board

	Panel() { reset(); }
	void reset() { tx.clear(); clear(); memset(light, 0, sizeof light); cal = lgt = false; cur = 0; sx = sy = 0; last = 0; }
	void button(int n, bool down) { tx.push((down ? 0x80 : 0) | (n & 0x3f)); tx.push(0); }

	void answers() { tx = held; }    // the board answers the calibration request itself: drop ours
	void receive(uint8_t d) {
		held = tx;
		if (cal) { if (d == 0xfd) tx.push(0xff); cal = false; return; }
		if (lgt) { light[d & 0x3f] = d >> 6; lgt = false; revision++; return; }
		if (d == 0xfb) { cal = true; return; }
		if (d == 0xff) { lgt = true; return; }
		display(d);
	}
	template<class A> void visit(A &a) { a(text); a(attr); a(light); a(tx); a(x); a(y); a(sx); a(sy); a(cur); a(last); a(cal); a(lgt); }
	void restored() { x = unsigned(x) % 40; sx = unsigned(sx) % 40; y &= 1; sy &= 1; text[0][40] = text[1][40] = 0; revision++; }
private:
	Fifo<256> held;
	int x = 0, y = 0, sx = 0, sy = 0; uint8_t cur = 0, last = 0; bool cal = false, lgt = false;
	void clear() { for (auto &l : text) { memset(l, ' ', 40); l[40] = 0; } memset(attr, 0, sizeof attr); x = y = 0; cur = 0; revision++; }
	void right() { if (++x >= 40) { x = 0; y ^= 1; } }
	void left() { if (--x < 0) { x = 39; y ^= 1; } }
	void display(uint8_t d) {
		if (last == 0xfa) { last = 0; return; }
		last = d;
		revision++;
		if (d >= 0x80 && d < 0xd0) { y = (d & 0x7f) >= 40; x = (d & 0x7f) % 40; }
		else if (d >= 0x20 && d <= 0x5f) { text[y][x] = d; attr[y][x] = cur; right(); }
		else switch (d) {
			case 0xd0: cur |= BLINK; break;
			case 0xd1: case 0xe8: cur = 0; break;
			case 0xd2: cur |= BLINK | UNDERLINE; break;
			case 0xd3: cur |= UNDERLINE; break;
			case 0xd4: right(); break;
			case 0xd5: left(); break;
			case 0xd6: case 0xfd: clear(); break;
			case 0xd9: attr[y][x] |= UNDERLINE; break;
			case 0xdb: attr[y][x] &= ~UNDERLINE; break;
			case 0xf5: sx = x; sy = y; cur = 0; break;
			case 0xf6: x = sx; y = sy; cur = attr[y][x]; break;
		}
	}
};
