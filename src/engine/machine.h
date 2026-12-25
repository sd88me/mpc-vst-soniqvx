// SPDX-License-Identifier: GPL-3.0-or-later
// The VFX as the plugin sees it, running on The Usual Suspects' SoniqVX board (third_party/tus): 68000, ES5505, ES5510, 68681.
// The front panel is ours (panel.h): the plugin reads its display and lamps and presses its buttons.
#pragma once
#include "panel.h"
#include "roms.h"
#include <memory>
#include <string>
#include <vector>

namespace soniqVxLib { class VFXMcu; }

class Machine {
public:
	enum Model { VFX };    // VFX OS 2.30; the SD-1 waits for its u37 / u38 dumps
	Panel panel;
	uint8_t *ram = nullptr;    // 64 K of battery backed RAM, big-endian
	uint16_t analog[8] = { 0x7fc0, 0x0000, 0xffc0, 0xccc0, 0xffc0, 0xffc0, 0x7fc0, 0x5540 };    // 10 bits, left justified
	Fifo<4096> midiIn;
	std::vector<uint8_t> *midiOut = nullptr;    // tests: where the VFX's own MIDI output goes

	Machine(); ~Machine();
	bool load(Model m, const std::string &dir, std::string &err);
	void save(std::vector<uint8_t> &out);
	bool restore(const uint8_t *p, size_t n);  // needs load(); false: not a snapshot of this firmware
	void reset();                              // power on; needs load()
	void enter() {} void leave() {}
	void tick(int32_t &l, int32_t &r);         // one output sample
	double sampleRate() const;
	void midi(uint8_t b) { midiIn.push(b); }
	unsigned rd8(uint32_t a);

private:
	std::unique_ptr<soniqVxLib::VFXMcu> mcu;
	std::vector<uint8_t> images[5];    // OS high, OS low, u14, u15, u16
	uint32_t osCrc = 0;
	uint64_t panelAt = 0, midiAt = 0;
	static constexpr int QUEUE = 64;    // samples the chip has made and tick() has not handed out
	int32_t ql[QUEUE], qr[QUEUE]; unsigned qin = 0, qout = 0;
	template<class A> void visit(A &a);
};
