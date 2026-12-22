// license:BSD-3-Clause
// The VFX as an MPC instrument (Akai MPC Plugin SDK). Parameter order is frozen: append only (tools/make_skin.py uses the same numbers).
//   0 data entry slider, 1 volume, 2..65 panel buttons 0..63, 66..145 display cells (row by row), 146..161 lamps 0..15
// The panel is the real one: buttons go to the firmware, the firmware draws the display and lights the lamps.
// Threads: the MPC's audio thread runs the machine; a worker loads the ROMs, boots, and tells the MPC what the display shows.
#include "mpc_plugin.h"
#include "engine/engine.h"
#include <chrono>
#include <dlfcn.h>
#include <memory>
#include <mutex>
#include <thread>

#ifndef VFX_NAME
#define VFX_NAME "VFX Beta"
#endif
#ifndef VFX_UID
#define VFX_UID "VfxB"
#endif

namespace {
enum { P_VALUE, P_VOLUME, P_BUTTON, P_CELL = P_BUTTON + 64, P_LAMP = P_CELL + 80, P_COUNT = P_LAMP + 16 };
constexpr const char *ROM_DIR = "vfx-roms";
constexpr float kValueDefault = 819.f / 1023;    // where the engine's slider stands at power-on

mpc::PluginInfo makeInfo() {
	mpc::PluginInfo i; i.name = VFX_NAME; i.vendor = "sd88me"; static_assert(sizeof VFX_UID == 5, "four characters");
	i.uniqueId = MPC_FOURCC(VFX_UID[0], VFX_UID[1], VFX_UID[2], VFX_UID[3]); i.version = 10; i.isInstrument = true; i.numInputs = 0; i.numOutputs = 2;
	return i;
}
// <plugin folder>/VST/x.so -> <plugin folder>/vfx-roms
std::string romDir() {
	if (const char *e = getenv("VFX_ROMS")) return e;    // tests
	static const int here = 0; Dl_info i; if (!dladdr(&here, &i) || !i.dli_fname) return ROM_DIR;
	std::string p = i.dli_fname; p = p.substr(0, p.find_last_of('/'));
	const size_t s = p.find_last_of('/');
	if (p.substr(s == std::string::npos ? 0 : s + 1) == "VST") p = s == std::string::npos ? "." : p.substr(0, s);
	return p + "/" + ROM_DIR;
}
thread_local bool t_telling = false;    // the MPC echoing back what the worker just told it
}

class VfxPlugin : public mpc::Plugin {
public:
	VfxPlugin() : mpc::Plugin(makeInfo()) {
		const auto add = [this](mpc::Param p, bool automate) { p.automatable = automate; addParam(p); };
		char id[16], name[24];
		add(mpc::floatParam("value", "Data Entry", 0, 100, kValueDefault * 100, "", 0), true);
		add(mpc::floatParam("volume", "Volume", 0, 100, 100, "", 0), true);
		for (int i = 0; i < 64; i++) { snprintf(id, sizeof id, "b%d", i); snprintf(name, sizeof name, "Button %d", i); add(mpc::boolParam(id, name, false), false); }
		for (int i = 0; i < 80; i++) { snprintf(id, sizeof id, "c%d", i); snprintf(name, sizeof name, "Display %d", i + 1); add(mpc::intParam(id, name, 0, 127, 0), false); }
		for (int i = 0; i < 16; i++) { snprintf(id, sizeof id, "l%d", i); snprintf(name, sizeof name, "Lamp %d", i); add(mpc::boolParam(id, name, false), false); }
		for (auto &c : cell_) c = 0;
		for (auto &l : lamp_) l = 0;
		for (auto &t : taps_) t = -1;
		for (auto &b : btn_) b = false;
		message("STARTING", "");
		worker_ = std::thread([this] { work(); });
	}
	~VfxPlugin() override { quit_ = true; worker_.join(); }

	void prepare(double rate, int) override { std::lock_guard<std::mutex> g(mu_); rate_ = rate; if (engine_) engine_->setRate(rate); }
	void reset() override { panic_ = true; }

	void parameterChanged(int i, float v) override {
		if (i == P_VALUE || i == P_VOLUME) { slider_[i] = int(v / 100 * 1023 + .5f) << 6; return; }
		if (i < P_BUTTON || i >= P_CELL || t_telling) return;
		const int b = i - P_BUTTON; const bool on = v >= .5f;
		if (btn_[b].exchange(on) == on) return;
		taps_[tapW_.fetch_add(1) % TAPS] = b;    // a tap: any change that is not ours (the worker lets the button up again)
	}
	bool formatValue(int i, float, std::string &out) override { if (i < P_BUTTON) return false; out.clear(); return true; }

	void saveExtraState(std::vector<uint8_t> &out) override {
		std::lock_guard<std::mutex> g(mu_);
		if (engine_) engine_->m.save(out); else out = pending_;    // not started yet: hand back what the project gave us
	}
	void loadExtraState(const uint8_t *p, size_t n) override {
		std::lock_guard<std::mutex> g(mu_);
		if (!engine_) { pending_.assign(p, p + n); return; }
		if (engine_->m.restore(p, n)) { engine_->clearTail(); held_.clear(); publish(engine_->m.panel); }
	}

	void process(mpc::ProcessContext &ctx) override {
		for (int i = 0; i < ctx.numMidiEvents; i++) {    // everything to MIDI channel 1, the VFX's own
			const mpc::MidiEvent &e = ctx.midi[i];
			if (e.size < 2 || e.data[0] < 0x80 || e.data[0] >= 0xf0 || e.status() == 0xc0 || nWait_ >= WAIT) continue;
			wait_[nWait_++] = e;
		}
		std::unique_lock<std::mutex> g(mu_, std::try_to_lock);
		for (int t = 0; !g && t < 50; t++) { std::this_thread::yield(); g.try_lock(); }    // a save or load takes well under a millisecond
		if (!g || !engine_) { if (g) nWait_ = 0; else for (int i = 0; i < nWait_; i++) wait_[i].sampleOffset = 0; return; }
		Machine &m = engine_->m;
		if (panic_.exchange(false)) { for (int k = 0; k < 128; k++) if (held_.on[k]) { m.midi(0x80); m.midi(k); m.midi(64); } held_.clear(); m.midi(0xb0); m.midi(64); m.midi(0); }
		for (int i = 0; i < 2; i++) { const int v = slider_[i].exchange(-1); if (v >= 0) m.analog[i == P_VALUE ? 3 : 5] = v; }
		buttons(m, ctx.numFrames);
		int at = 0;
		for (int i = 0; i < nWait_; i++) {
			const mpc::MidiEvent &e = wait_[i]; const int to = std::min(std::max(e.sampleOffset, at), ctx.numFrames);
			engine_->render(ctx.outputs[0] + at, ctx.outputs[1] + at, to - at); at = to;
			m.midi(e.status()); m.midi(e.data[1] & 127); if (e.size > 2) m.midi(e.data[2] & 127);
			if (e.isNoteOn()) held_.on[e.data[1] & 127] = true; else if (e.isNoteOff()) held_.on[e.data[1] & 127] = false;
		}
		nWait_ = 0;
		engine_->render(ctx.outputs[0] + at, ctx.outputs[1] + at, ctx.numFrames - at);
		if (m.panel.revision != seen_) publish(m.panel);
	}

private:
	static constexpr int TAPS = 64, WAIT = 1024;
	std::mutex mu_;                                   // the engine: audio thread, project save / load, worker
	std::unique_ptr<Engine> engine_; std::vector<uint8_t> pending_; double rate_ = 44100;
	std::atomic<bool> quit_{ false }, panic_{ false };
	std::atomic<int> slider_[2] = { { -1 }, { -1 } }, taps_[TAPS]; std::atomic<unsigned> tapW_{ 0 }; unsigned tapR_ = 0;
	std::atomic<bool> btn_[64]; int down_ = -1, frames_ = 0;
	mpc::MidiEvent wait_[WAIT]; int nWait_ = 0;
	struct Held { bool on[128] = {}; void clear() { memset(on, 0, sizeof on); } } held_;
	std::atomic<uint8_t> cell_[80], lamp_[16]; uint32_t seen_ = 0;    // cell: character - 32, +64 underlined, +128 blinking
	std::thread worker_;

	// one tap at a time: 70 ms down, 40 ms up
	void buttons(Machine &m, int n) {
		if ((frames_ -= n) > 0) return;
		frames_ = 0;
		if (down_ >= 0) { m.panel.button(down_, false); down_ = -1; frames_ = int(rate_ * .04); return; }
		const int b = taps_[tapR_ % TAPS].exchange(-1); if (b < 0) return;
		tapR_++; m.panel.button(down_ = b, true); frames_ = int(rate_ * .07);
	}
	void publish(const Panel &p) {
		seen_ = p.revision;
		for (int i = 0; i < 80; i++) {
			const uint8_t c = p.text[i / 40][i % 40] - 32, a = p.attr[i / 40][i % 40];
			cell_[i].store((c < 64 ? c : 0) | (a & Panel::UNDERLINE ? 64 : 0) | (a & Panel::BLINK ? 128 : 0), std::memory_order_relaxed);
		}
		for (int i = 0; i < 16; i++) lamp_[i].store(p.light[i], std::memory_order_relaxed);
	}
	void message(const std::string &a, const std::string &b) {
		for (int r = 0; r < 2; r++) { const std::string &s = r ? b : a; for (size_t i = 0; i < 40; i++) { const int c = i < s.size() ? toupper(s[i]) - 32 : 0; cell_[r * 40 + i] = c >= 0 && c < 64 ? c : 0; } }
	}

	static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
	void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

	bool start() {    // load, then boot at full speed (or go straight to the project's state)
		auto e = std::make_unique<Engine>(); std::string missing;
		if (!e->m.load(Machine::VFX, romDir(), missing)) { message("ROMS MISSING IN VFX-ROMS:", missing); return false; }
		e->reset();
		std::vector<uint8_t> want; double rate;
		for (;;) {
			{ std::lock_guard<std::mutex> g(mu_); want.swap(pending_); rate = rate_; }
			const bool restored = !want.empty() && e->m.restore(want.data(), want.size());
			if (!restored) for (int k = 0; k < 340; k++) {    // 3.4 s of machine time
				e->m.enter(); for (int i = 0; i < 298; i++) { int32_t l, r; e->m.tick(l, r); } e->m.leave();
				if (k % 10 == 0) publish(e->m.panel);
				if (quit_) return false;
				std::lock_guard<std::mutex> g(mu_); if (!pending_.empty()) break;
			}
			e->setRate(rate);
			std::lock_guard<std::mutex> g(mu_);
			if (!pending_.empty()) { want.clear(); continue; }    // a project arrived meanwhile
			if (rate != rate_) e->setRate(rate_);
			publish(e->m.panel); engine_ = std::move(e); return true;
		}
	}

	float tokens_ = 32; double tokenAt_ = 0;
	void tell(int i, float plain) {    // paced: a burst of many hundreds can lock up the MPC
		for (;;) { const double t = now(); tokens_ = std::min(32.f, tokens_ + float((t - tokenAt_) * 2000)); tokenAt_ = t; if (tokens_ >= 1) break; std::this_thread::sleep_for(std::chrono::microseconds(300)); }
		tokens_ -= 1;
		t_telling = true; set(i, plain); notifyHostParameterChanged(i); t_telling = false;
	}
	void work() {
		tokenAt_ = now(); double retry = 0, up[64] = {}; bool ready = false;
		while (!quit_) {
			const double t = now();
			if (!ready && t >= retry) { ready = start(); retry = now() + 3; }
			const bool lit = std::fmod(t, .8) < .4;
			for (int i = 0; i < 80 && !quit_; i++) {
				const int c = cell_[i], want = c & 128 && !lit ? 0 : c & 127;
				if (getInt(P_CELL + i) != want) tell(P_CELL + i, want);
			}
			for (int i = 0; i < 16; i++) { const int l = lamp_[i]; const bool on = l == 2 || (l == 3 && lit); if (getBool(P_LAMP + i) != on) tell(P_LAMP + i, on); }
			for (int i = 0; i < 64; i++) if (btn_[i]) { if (up[i] == 0) up[i] = t + .15; else if (t >= up[i]) { up[i] = 0; btn_[i] = false; tell(P_BUTTON + i, 0); } } else up[i] = 0;
			nap(25);
		}
	}
};
MPC_PLUGIN_ENTRY(VfxPlugin)
