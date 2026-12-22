// license:BSD-3-Clause
// Wiring after MAME's esq5505.cpp (R. Belmont, Parduz, Christian Brunschen, Phil Bennett).
// Ensoniq VFX / VFX-SD / SD-1: 68000 + ES5505 + ES5510 + 68681 + front panel. No floppy, no cartridge.
#pragma once
#include "otis.h"
#include "esp.h"
#include "duart.h"
#include "panel.h"
#include <deque>
#include <string>
#include <vector>

class Machine : Duart::Host {
public:
	enum Model { VFX, VFXSD, SD1_32 };
	Otis otis; Esp esp; Duart duart; Panel panel;
	Model model = VFX;
	std::vector<uint8_t> os;                  // big-endian image
	std::vector<uint8_t> ram, seqram;         // big-endian, battery backed
	std::vector<int16_t> wave0, wave1;
	uint16_t analog[8] = { 0x7fc0, 0x0000, 0xffc0, 0xccc0, 0xffc0, 0xffc0, 0x7fc0, 0x5540 };
	std::deque<uint8_t> midiIn;
	std::vector<uint8_t> midiOut;
	int64_t now = 0, base = 0;                // CPU cycles
	double cpuHz = 10e6;

	Machine(); ~Machine();
	bool load(Model m, const std::string &dir, std::string &err);
	void reset();
	void enter(); void leave();                // bracket every run of tick() on a thread
	void tick(int32_t &l, int32_t &r);        // one output sample
	double sampleRate() const { return cpuHz / (16 * otis.voices()); }
	void midi(uint8_t b) { midiIn.push_back(b); }

	unsigned rd8(uint32_t a), rd16(uint32_t a);
	void wr8(uint32_t a, unsigned d), wr16(uint32_t a, unsigned d);
	unsigned fetch16(uint32_t a);
	int intAck(int level);
	uint32_t pc();
	uint64_t unmapped = 0; uint32_t lastUnmapped = 0;
	bool useEsp = true;
private:
	std::vector<uint8_t> cpu;
	int64_t sampleEnd = 0, panelAt = 0, midiAt = 0;
	bool espHalted = true, duartLine = false, running = false;
	uint8_t outPort = 0xff;
	int64_t cycleNow() const;
	void lines();
	void duartTx(int ch, uint8_t b) override;
	void duartOut(uint8_t v) override;
	void duartIrq(bool on) override;
};
