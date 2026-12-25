// SPDX-License-Identifier: GPL-3.0-or-later
#include "machine.h"
#include "soniqVx/soniqVxCore.hpp"
#include <deque>

using soniqVxLib::VFXMcu;

Machine::Machine() = default;
Machine::~Machine() = default;

bool Machine::load(Model, const std::string &d, std::string &err) {
	Roms roms; roms.scan(d);
	const int need[] = { Roms::VFX_HI, Roms::VFX_LO, Roms::U14, Roms::U15, Roms::U16 };
	err.clear();
	for (int i : need) if (roms.f[i].empty()) err += (err.empty() ? "" : ", ") + std::string(Roms::name(i));
	if (!err.empty()) return false;
	for (int i = 0; i < 5; i++) images[i] = roms.f[need[i]];
	osCrc = Roms::crc(images[1].data(), images[1].size(), Roms::crc(images[0].data(), images[0].size()));
	return true;
}

void Machine::reset() {
	VFXMcu::RomSet set;
	set.traits.model = soniqVxLib::Model::Vfx;
	set.os_hi = images[0]; set.os_lo = images[1]; set.u34 = images[2]; set.u35 = images[3]; set.u36 = images[4];
	mcu = std::make_unique<VFXMcu>(set);
	ram = mcu->osram.data();
	panel.reset(); midiIn.clear(); panelAt = midiAt = 0; qin = qout = 0;
	mcu->set_duart_b_tx_callback([this](uint8_t b) { panel.receive(b); panel.answers(); });
	mcu->set_duart_a_tx_callback([this](uint8_t b) { if (midiOut) midiOut->push_back(b); });
	mcu->set_audio_sample_callback([this](int16_t l, int16_t r) { ql[qin % QUEUE] = l; qr[qin % QUEUE] = r; qin++; });
}

double Machine::sampleRate() const { return double(mcu->cpu_clock_hz()) / (16 * (mcu->otis.get_active_voices() + 1)); }
unsigned Machine::rd8(uint32_t a) { return mcu->read8(a); }

void Machine::tick(int32_t &l, int32_t &r) {
	const uint64_t now = mcu->getCycles(); const uint32_t hz = mcu->cpu_clock_hz();
	const auto free = [this](int ch) { return !mcu->duart.debug_chan_pending_rx_size(ch) && mcu->duart.debug_chan_rx_fifo_num(ch) < 3; };
	if (now >= panelAt && !panel.tx.empty() && free(1)) { mcu->inject_panel_byte(panel.tx.pop()); panelAt = now + hz * 11ull / 62500; }
	if (now >= midiAt && !midiIn.empty() && free(0)) { mcu->inject_midi_byte(midiIn.pop()); midiAt = now + hz * 10ull / 31250; }
	for (int i = 0; i < 8; i++) mcu->analog_values[i] = analog[i] >> 6;
	while (qin == qout) mcu->run();
	l = ql[qout % QUEUE]; r = qr[qout % QUEUE]; qout++;
}

// ---- snapshot: "SDX2", firmware CRC, plain size, body CRC, body length, body (runs of zeros packed) ----
namespace {
struct Writer {
	std::vector<uint8_t> v;
	void raw(const void *p, size_t n) { v.insert(v.end(), (const uint8_t *)p, (const uint8_t *)p + n); }
	template<class T> void operator()(T &t) { raw(&t, sizeof t); }
	template<class T> void operator()(std::deque<T> &d) { uint32_t n = d.size(); (*this)(n); for (auto &x : d) (*this)(x); }
};
struct Reader {
	const uint8_t *p, *end;
	void raw(void *d, size_t n) { if (size_t(end - p) < n) { p = end; return; } memcpy(d, p, n); p += n; }
	template<class T> void operator()(T &t) { raw(&t, sizeof t); }
	template<class T> void operator()(std::deque<T> &d) { uint32_t n = 0; (*this)(n); d.resize(n <= 16 ? n : 0); for (auto &x : d) (*this)(x); }
};
void put32(std::vector<uint8_t> &o, uint32_t v) { for (int i = 0; i < 4; i++) o.push_back(v >> (8 * i)); }
uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
}
template<class A> void Machine::visit(A &a) {
	mcu->visit(a, false); panel.visit(a); a(analog); a(midiIn); a(panelAt); a(midiAt); a(ql); a(qr); a(qin); a(qout);
}
void Machine::save(std::vector<uint8_t> &out) {
	Writer w; visit(w);
	out.assign({ 'S', 'D', 'X', '2' });
	put32(out, osCrc); put32(out, VFXMcu::cpu_plain_size()); put32(out, Roms::crc(w.v.data(), w.v.size())); put32(out, w.v.size());
	for (size_t i = 0; i < w.v.size();) {    // a zero byte is followed by the run length - 1
		if (w.v[i]) { out.push_back(w.v[i++]); continue; }
		size_t n = 1; while (n < 256 && i + n < w.v.size() && !w.v[i + n]) n++;
		out.push_back(0); out.push_back(n - 1); i += n;
	}
}
bool Machine::restore(const uint8_t *p, size_t n) {
	if (n < 20 || memcmp(p, "SDX2", 4) || get32(p + 4) != osCrc || get32(p + 8) != VFXMcu::cpu_plain_size()) return false;
	const size_t len = get32(p + 16);
	if (!mcu) { if (images[0].empty()) return false; reset(); }
	if (len > 1 << 20) return false;
	std::vector<uint8_t> v; v.reserve(len);
	for (size_t i = 20; i < n && v.size() <= len; i++) { if (p[i]) v.push_back(p[i]); else if (++i < n) v.insert(v.end(), p[i] + 1, 0); }
	if (v.size() != len || get32(p + 12) != Roms::crc(v.data(), v.size())) return false;
	Reader r{ v.data(), v.data() + v.size() }; visit(r);
	mcu->esp.restored(); panel.restored(); mcu->refresh_irq_lines();
	return true;
}
