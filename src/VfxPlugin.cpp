// license:BSD-3-Clause
// The VFX as an MPC instrument (Akai MPC Plugin SDK). Parameter order is frozen: append only (tools/make_skin.py uses the same numbers).
//   0 data entry slider, 1 volume, 2..65 panel buttons 0..63, 66..145 display cells (row by row), 146..161 lamps 0..15
//   162.. the editor: settings of the selected voice, of the sound, ten effect knobs, then selectors and lettering (src/edit_params.h, from tools/params.py)
//   404.. favourites (the MPC's PRESET menu: program 0 is the current sound, 1..64 the favourites) and the keyboard that names them
// An edit goes to the firmware as its own "parameter change" message and is read back from the sound in RAM, so the knobs always show the truth.
// The panel is the real one: buttons go to the firmware, the firmware draws the display and lights the lamps.
// Threads: the MPC's audio thread runs the machine; a worker loads the ROMs, boots, and tells the MPC what the display shows.
#include "mpc_plugin.h"
#include "engine/engine.h"
#include "edit_params.h"
#include "favourites.h"
#include <chrono>
#include <dlfcn.h>
#include <memory>
#include <mutex>
#include <thread>

#ifndef VFX_NAME
#define VFX_NAME "SoniqVX"
#endif
#ifndef VFX_UID
#define VFX_UID "VfxB"
#endif

namespace {
enum { P_VALUE, P_VOLUME, P_BUTTON, P_CELL = P_BUTTON + 64, P_LAMP = P_CELL + 80, P_COUNT = P_LAMP + 16 };
static_assert(int(P_COUNT) == int(P_EDIT), "tools/params.py");
constexpr int NE = NV + NG + FXK, NW = NE + 1, VSTAT = NE;    // everything that can be edited; the last one is the voice on / off
constexpr int R_NUMBER = 0x87a4, R_POINTER = 0x87a5, R_SYSEX = 0xce0b, EDITED = 0xffa418, PATCHES = 509;    // VFX OS 2.30, docs/EDITING.md
constexpr const char *ROM_DIR = "vfx-roms";
constexpr float kValueDefault = 819.f / 1023;    // where the engine's slider stands at power-on

mpc::PluginInfo makeInfo() {
	mpc::PluginInfo i; i.name = VFX_NAME; i.vendor = "sd88me"; static_assert(sizeof VFX_UID == 5, "four characters");
	i.uniqueId = MPC_FOURCC(VFX_UID[0], VFX_UID[1], VFX_UID[2], VFX_UID[3]); i.version = 101; i.isInstrument = true; i.numInputs = 0; i.numOutputs = 2;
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
std::string favFile() { const char *e = getenv("VFX_FAVS"); return e ? e : romDir() + "/vfx-favourites.dat"; }    // beside the ROMs: kept when the plugin is updated
enum { K_ADD, K_DEL, K_KEYS };                   // taps: +FAV, -FAV, then the keyboard
enum { FAV_FULL = FAVS + 1, FAV_ERROR };          // what "favnow" shows besides a favourite
constexpr int EXIT = 50;                         // the button under *EXIT* on the page a received sound opens
static_assert(FAVS == Favourites::SLOTS && sizeof KEYCAPS - 1 + 3 == NKEYS, "tools/params.py");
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
		for (int i = 0; i < NV + NG; i++) {
			const Edit &e = EDITS[i];
			if (e.options >= 0) add(mpc::choiceParam(e.id, e.name, std::vector<std::string>(OPTIONS[e.options], OPTIONS[e.options] + e.hi + 1)), false);
			else add(mpc::intParam(e.id, e.name, e.lo, e.hi, std::max(e.lo, 0)), false);
		}
		for (int i = 0; i < FXK; i++) { snprintf(id, sizeof id, "fxk%d", i); snprintf(name, sizeof name, "Effect %d", i + 1); add(mpc::floatParam(id, name, 0, 1, 0), false); }
		add(mpc::choiceParam("voice", "Voice", { "1", "2", "3", "4", "5", "6" }), false);
		for (int i = 0; i < 6; i++) { snprintf(id, sizeof id, "von%d", i + 1); snprintf(name, sizeof name, "Voice %d On", i + 1); add(mpc::boolParam(id, name, false), false); }
		add(mpc::choiceParam("vstat", "Voice On", { "OFF", "ON" }), false);
		add(mpc::intParam("bank", "Bank", 0, 9, 0), false); add(mpc::intParam("tile", "Sound", 0, 6, 6), false);
		add(mpc::boolParam("prev", "Previous Sound", false), false); add(mpc::boolParam("next", "Next Sound", false), false);
		add(mpc::choiceParam("patch", "Patch Select", { "0 0", "0 *", "* 0", "* *" }), false);
		add(mpc::intParam("timbre", "Timbre", 0, 127, 64), true); add(mpc::intParam("release", "Release", 0, 127, 64), true);
		{ std::vector<std::string> n; for (int i = 0; i <= LISTS; i++) n.push_back(std::to_string(i)); add(mpc::choiceParam("open", "List", n), false); }
		{ std::vector<std::string> n; for (int i = 0; i <= FXK; i++) n.push_back(std::to_string(i)); add(mpc::choiceParam("fxcount", "Effect Knobs", n), false); }
		for (int i = 0; i < NTEXT; i++) { snprintf(id, sizeof id, "t%d", i); snprintf(name, sizeof name, "Text %d", i + 1); add(mpc::intParam(id, name, 0, 127, 0), false); }
		add(mpc::boolParam("fav_add", "Add Favourite", false), false); add(mpc::boolParam("fav_del", "Delete Favourite", false), false);
		add(mpc::intParam("favnow", "Favourite", 0, FAV_ERROR, 0), false); add(mpc::choiceParam("kb_open", "Keyboard", { "OFF", "ON" }), false);
		for (int i = 0; i < 11; i++) { snprintf(id, sizeof id, "n%d", i); snprintf(name, sizeof name, "Name %d", i + 1); add(mpc::intParam(id, name, 0, 127, 0), false); }
		for (int i = 0; i < NKEYS; i++) { snprintf(id, sizeof id, "key%d", i); snprintf(name, sizeof name, "Key %d", i + 1); add(mpc::boolParam(id, name, false), false); }
		for (int v = 0; v < 6; v++) { snprintf(id, sizeof id, "vw%d", v + 1); snprintf(name, sizeof name, "Voice %d Wave", v + 1); const Edit &e = EDITS[E_WAVE]; add(mpc::choiceParam(id, name, std::vector<std::string>(OPTIONS[e.options], OPTIONS[e.options] + e.hi + 1)), false); }
		favs_.open(favFile()); addProgram("Current Sound", {}); for (int i = 0; i < FAVS; i++) { addProgram("--", {}); programs_.back().name.reserve(32); }
		namePrograms();
		for (auto &k : keys_) k = -1;
		for (auto &k : keyAt_) k = 0;
		for (auto &w : want_) w = -1;
		for (auto &v : val_) v = 0;
		for (auto &t : touched_) t = 0;
		for (auto &t : txt_) t = 0;
		for (auto &c : cc_) c = -1;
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
		if (i >= P_VWAVE) return;    // shown only
		if (i >= P_FAV) { if (!t_telling) tapped(i, v >= .5f); return; }
		if (i < P_BUTTON || (i >= P_CELL && i < P_EDIT) || i >= P_TEXT || t_telling) return;
		if (i >= P_EDIT) { edited(i, v); return; }
		const int b = i - P_BUTTON; const bool on = v >= .5f;
		if (btn_[b].exchange(on) == on) return;
		taps_[tapW_.fetch_add(1) % TAPS] = b;    // a tap: any change that is not ours (the worker lets the button up again)
	}
	bool formatValue(int i, float v, std::string &out) override { 
		if (i < P_BUTTON) return false;
		if (i >= P_UI && i < P_TEXT) return false;
		if (i == P_FAV + 2) {
			const int n = int(std::lround(v)); out = n == FAV_FULL ? "ALL 64 IN USE" : n == FAV_ERROR ? "CAN'T SAVE" : n ? std::to_string(n) + "  " + favs_.name(n - 1) : "NONE"; return true;
		}
		if (i == P_FAV + 3 || i >= P_VWAVE) return false;
		if (i < P_EDIT || i >= P_TEXT) { out.clear(); return true; }
		const int k = i - P_EDIT; const Edit *e = def(k, fxType_);
		if (!e) { out.clear(); return true; }
		if (k < NV + NG && e->options >= 0) return false;
		show(*e, k < NV + NG ? int(std::lround(v)) : fromKnob(*e, v), out); return true;
	}

	void saveExtraState(std::vector<uint8_t> &out) override {
		std::lock_guard<std::mutex> g(mu_);
		if (engine_) engine_->m.save(out); else out = pending_;    // not started yet: hand back what the project gave us
	}
	void loadExtraState(const uint8_t *p, size_t n) override {
		std::lock_guard<std::mutex> g(mu_);
		pick_ = 0; ignoreUntil_ = now() + 2; kbOpen_ = false;    // the MPC picks the saved preset again after a project load: the project's sound wins
		if (!engine_) { pending_.assign(p, p + n); return; }
		if (engine_->m.restore(p, n)) { engine_->clearTail(); held_.clear(); publish(engine_->m.panel); readBack(engine_->m, true); }
		forget();    // the settings that came with the project are in the state already; a damaged one must not half apply
	}

	void process(mpc::ProcessContext &ctx) override {
		for (int i = 0; i < ctx.numMidiEvents; i++) {    // everything to MIDI channel 1, the VFX's own
			const mpc::MidiEvent &e = ctx.midi[i];
			if (e.size < 2 || e.data[0] < 0x80 || e.data[0] >= 0xf0 || e.status() == 0xc0 || nWait_ >= WAIT) continue;
			wait_[nWait_++] = e;
		}
		std::unique_lock<std::mutex> g(mu_, std::try_to_lock);
		for (int t = 0; !g && t < 50; t++) { std::this_thread::yield(); (void)!g.try_lock(); }    // a save or load takes well under a millisecond
		if (!g || !engine_) { if (g) nWait_ = 0; else for (int i = 0; i < nWait_; i++) wait_[i].sampleOffset = 0; return; }
		Machine &m = engine_->m;
		if (panic_.exchange(false)) { for (int k = 0; k < 128; k++) if (held_.on[k]) { m.midi(0x80); m.midi(k); m.midi(64); } held_.clear(); m.midi(0xb0); m.midi(64); m.midi(0); }
		for (int i = 0; i < 2; i++) { const int v = slider_[i].exchange(-1); if (v >= 0) m.analog[i == P_VALUE ? 3 : 5] = v; }
		buttons(m, ctx.numFrames); edits(m, ctx.numFrames);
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

	// ---- the editor -------------------------------------------------------------------------------------------------------
	std::atomic<int> want_[NW], val_[NW];             // want: voice << 16 | value + 1000, -1 nothing to do; val: what the sound holds now
	std::atomic<double> touched_[P_END - P_EDIT];     // when the MPC last moved it: no read-back under a finger
	std::atomic<uint8_t> txt_[NTEXT];
	std::atomic<int> voice_{ 0 }, patch_{ 0 }, fxType_{ 0 }, bank_{ 0 }, number_{ 0 }, select_{ -1 }, step_{ 0 }, cc_[3], voices_{ 0 }, oct_{ 0 }, semi_{ 0 }, perf_{ -1 };
	std::atomic<int> vwave_[6] = {}; std::atomic<int> level_[2] = { { 64 }, { 64 } }; std::atomic<bool> close_{ false }; std::atomic<int> tapped_[2] = { { 0 }, { 0 } };
	int sent_[NW] = {}, tries_[NW] = {}, turn_ = 0, last_[NW] = {}, lastNumber_ = -1; int64_t retry_[NW] = {}, clock_ = 0, quiet_ = 0, readAt_ = 0;

	static const Edit *def(int k, int fx) {
		if (k < NV + NG) return &EDITS[k];
		const FxPage &p = FXPAGES[mpc::clamp(fx, 0, int(sizeof FXPAGES / sizeof *FXPAGES) - 1)]; k -= NV + NG;
		return k < p.n ? &p.e[k] : nullptr;
	}
	static int fromKnob(const Edit &e, float v) { return e.lo + int(std::lround(v * (e.hi - e.lo))); }
	static float toKnob(const Edit &e, int v) { return float(v - e.lo) / (e.hi - e.lo); }
	static int scaled(int v) { return v < 0 ? -SHOWN[std::min(-v, 127)] : SHOWN[std::min(v, 127)]; }
	static void show(const Edit &e, int v, std::string &out) {
		char b[16]; static const char *const N[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
		switch (e.shown) {
			case F_LEVEL: snprintf(b, sizeof b, "%d", scaled(v)); break;
			case F_ZONE: if (v == -128) { out = "ZONE"; return; }    // fall through
			case F_AMOUNT: snprintf(b, sizeof b, "%+d", scaled(v)); break;
			case F_SIGNED: snprintf(b, sizeof b, "%+d", v); break;
			case F_NOTE: snprintf(b, sizeof b, "%s%d", N[v % 12], v / 12 - 1); break;
			case F_NIBBLE: snprintf(b, sizeof b, "%d", SHOWN[(v << 3 | v >> 1) & 127]); break;
			case F_DOUBLE: snprintf(b, sizeof b, "%d", v * 2); break;
			case F_OPTIONS: out = OPTIONS[e.options][mpc::clamp(v, 0, e.hi)]; return;
			default: snprintf(b, sizeof b, "%d", v);
		}
		out = b;
	}
	// a control moved (any thread)
	void edited(int i, float v) {
		touched_[i - P_EDIT] = now();
		const int k = i - P_EDIT;
		if (k < NE) {
			const Edit *e = def(k, fxType_); if (!e) return;
			const int x = k < NV + NG ? int(std::lround(v)) : fromKnob(*e, v);
			if (e->options >= 0) close_ = true;
			if (x == val_[k] && want_[k] < 0) return;
			want_[k] = voice_ << 16 | (x + 1000); return;
		}
		const int x = int(std::lround(v)), u = i - P_UI;
		if (u == U_VOICE) voice_ = x;
		else if (u == U_VSTAT) { if (x != (voices_ >> voice_ & 1)) want_[VSTAT] = voice_ << 16 | (x + 1000); }
		else if (u == U_BANK) bank_ = x;
		else if (u == U_TILE) { if (x < 6 && bank_ * 6 + x != number_) select_ = bank_ * 6 + x; }
		else if (u == U_PREV || u == U_NEXT) { const bool n = u == U_NEXT; if (tapped_[n].exchange(x) != x) step_ += n ? 1 : -1; }    // any change is a tap
		else if (u == U_PATCH) { if (patch_.exchange(x) != x) cc_[0] = x * 32 + 16; }
		else if (u == U_TIMBRE || u == U_RELEASE) { const int c = u == U_RELEASE; if (level_[c].exchange(x) != x) cc_[1 + c] = x; }
	}
	void forget() { load_ = 0; fav_ = 0; for (auto &w : want_) w = -1; for (auto &c : cc_) c = -1; select_ = -1; step_ = 0; }

	// the current sound, one byte in two; false while the firmware is starting
	static bool sound(Machine &m, uint32_t &p) {
		p = m.ram[R_POINTER] << 16 | m.ram[R_POINTER + 1] << 8 | m.ram[R_POINTER + 2];
		return (p >= 0x3c8 && p < 0x10000 - 1060) || (p >= 0xff0000 && p <= 0xffffff - 1060) || (p >= 0xc00000 && p < 0xc40000 - 1060);
	}
	static int unpack(int stored, uint8_t b) {
		switch (stored) {
			case D_U7: return b & 127;
			case D_S: return int8_t(b);
			case D_HI: return b >> 4;
			case D_LO: return b & 15;
			case D_BIT0: return b & 1;
			case D_BIT4: return b >> 4 & 1;
			case D_BIT5: return b >> 5 & 1;
			case D_BIT7: return b >> 7;
			case D_OCT: return int8_t(b) / 12;
			case D_SEMI: return int8_t(b) % 12;
		}
		return b;
	}
	static void send(Machine &m, int voice, int page, int slot, int v) {
		for (int b : { 0xf0, 0x0f, 5, 0, 0, 0 }) m.midi(b);
		for (int b : { 1, voice, page, slot, v >> 8 & 255, v & 255 }) { m.midi(b >> 4); m.midi(b & 15); }
		m.midi(0xf7);
	}
	// audio thread: one message at a time, repeated until the sound holds the value (the firmware is deaf while it loads an effect)
	void edits(Machine &m, int frames) {
		clock_ += frames; const auto ms = [this](double t) { return int64_t(t * rate_ / 1000); };
		m.ram[R_SYSEX] = 1;
		uint32_t p; if (!sound(m, p)) return;
		if (load_ && loading(m, p)) return;
		if (clock_ >= quiet_ && m.midiIn.empty()) {
			const int st = step_.exchange(0); int s = select_.exchange(-1);
			if (st) s = (std::max(lastNumber_, 0) + st % 60 + 60) % 60;
			for (int c = 0; c < 3 && s < 0; c++) { const int v = cc_[c].exchange(-1); if (v >= 0) { m.midi(0xb0); m.midi(70 + c); m.midi(v); } }
			if (s >= 0) { for (auto &w : want_) w = -1; m.midi(0xc0); m.midi(s); quiet_ = clock_ + ms(60); }
			else for (int n = 0; n < NW; n++) {
				const int k = (turn_ + n) % NW; int w = want_[k]; if (w < 0) continue;
				const int voice = w >> 16, v = (w & 0xffff) - 1000; const uint32_t at = p + 2 * voice * 83;
				const Edit *e = k == VSTAT ? nullptr : def(k, m.rd8(p + 2 * 529));
				if (k != VSTAT && !e) { want_[k].compare_exchange_strong(w, -1); continue; }
				int page = 38, slot = voice, out = v; bool done;
				if (!e) done = (m.rd8(p + 2 * (PATCHES + patch_)) >> voice & 1) == v;
				else {
					const uint32_t a = k < NV ? at : p; const uint8_t b = m.rd8(a + 2 * e->byte); page = e->page; slot = e->slot;
					if (e->stored == D_OCT || e->stored == D_SEMI) {
						(e->stored == D_OCT ? oct_ : semi_) = v; const int total = oct_ * 12 + semi_, o = int8_t(b) / 12, x = total - o * 12;
						done = int8_t(b) == total; slot = std::abs(x) <= 12; out = slot ? x : total / 12;
					} else {
						done = unpack(e->stored, b) == v;
						if (e->stored == D_BIT4 || e->stored == D_BIT5) { page = 14; slot = 0; out = e->stored == D_BIT4 ? (b >> 4 & 2) | v : v << 1 | (b >> 4 & 1); }    // both filter types are one setting
						if (e->stored == D_KLO) out = v << 8 | m.rd8(a + 2 * (e->byte + 1));
						if (e->stored == D_KHI) out = m.rd8(a + 2 * (e->byte - 1)) << 8 | v;
					}
				}
				if (done || (tries_[k] > 8 && sent_[k] == w)) { want_[k].compare_exchange_strong(w, -1); tries_[k] = 0; continue; }
				if (sent_[k] == w && clock_ < retry_[k]) continue;
				if (page >= 29 && page < 32 && p != EDITED) { send(m, 0, 13, 1, m.rd8(p + 2 * 49)); quiet_ = clock_ + ms(60); break; }    // an effect setting is lost as the first edit of a sound: touch the cutoff first
				tries_[k] = sent_[k] == w ? tries_[k] + 1 : 0; sent_[k] = w; retry_[k] = clock_ + ms(k == E_FXTYPE ? 900 : 60 << std::min(tries_[k], 3));
				send(m, k < NV || k == VSTAT ? voice : 0, page, slot, out); quiet_ = clock_ + ms(8); turn_ = k + 1; break;
			}
		}
		if (clock_ >= readAt_) { readAt_ = clock_ + ms(20); readBack(m, false); }
	}
	void readBack(Machine &m, bool now) {    // a value counts once it was the same twice: the firmware may be copying the sound
		uint32_t p; if (!sound(m, p)) return;
		const int voice = voice_, fx = m.rd8(p + 2 * 529), mask = m.rd8(p + 2 * (PATCHES + patch_)) & 63;
		for (int k = 0; k < NE; k++) {
			const Edit *e = def(k, fx); if (!e) { val_[k] = 0; continue; }
			const uint8_t b = m.rd8(p + 2 * (e->byte + (k < NV ? voice * 83 : 0)));
			if (k == E_OCT && want_[E_OCT] < 0 && want_[E_SEMI] < 0 && oct_ * 12 + semi_ != int8_t(b)) { oct_ = int8_t(b) / 12; semi_ = int8_t(b) % 12; }    // +1 octave -1 stays as set, not 11
			const int v = k == E_OCT ? int(oct_) : k == E_SEMI ? int(semi_) : unpack(e->stored, b);
			if (now || v == last_[k]) val_[k] = mpc::clamp(v, e->lo, e->hi);
			last_[k] = v;
		}
		fxType_ = fx; voices_ = mask;
		for (int v = 0; v < 6; v++) vwave_[v] = mpc::clamp(int(m.rd8(p + 2 * (v * 83 + 74))), 0, 108);
		int number = m.ram[R_NUMBER];    // 255 once the sound is edited: keep the number, or find it by name in a project just opened
		if (number >= 60) { number = lastNumber_; if (now || number < 0) { number = 0; for (int n = 59; n > 0; n--) { bool same = true; for (int i = 498; i < 509 && same; i++) same = m.ram[0x3c8 + 1060 * (n % 30) + n / 30 + 2 * i] == m.rd8(p + 2 * i); if (same) number = n; } } }
		if (number != lastNumber_) { lastNumber_ = number; bank_ = number / 6; perf_ = m.rd8(p + 2 * 517) & 127; }
		if (fav_ && p != favAt_) { if (p == EDITED) favAt_ = p; else fav_ = 0; }    // edited it stays the favourite; another sound was chosen
		if (!now && !fav_ && p != EDITED && p != soundAt_) left_ = true;
		soundAt_ = p;
		bool own = fav_ > 0;    // not one of the sixty
		if (!own && p == EDITED) for (int i = 498; i < 509 && !own; i++) own = m.ram[0x3c8 + 1060 * (number % 30) + number / 30 + 2 * i] != m.rd8(p + 2 * i);
		number_ = own ? -100 : number;
		// lettering: "INT0 TRANS-TINE", "V2 EL-PIANO", the wave, six sound names
		const int wave = mpc::clamp(int(m.rd8(p + 2 * (voice * 83 + 74))), 0, 108); const char *const *waves = OPTIONS[EDITS[E_WAVE].options];
		char t[NTEXT + 1]; memset(t, ' ', sizeof t); char head[24];
		snprintf(head, sizeof head, own ? fav_ ? "FAV  " : "EDIT " : "INT%d ", number / 6); memcpy(t, head, 5); for (int i = 0; i < 11; i++) t[5 + i] = fav_ ? favName_[i] : m.rd8(p + 2 * (498 + i));
		t[16] = 'V'; t[17] = '1' + voice; for (int i = 0; i < 9 && waves[wave][i]; i++) t[19 + i] = t[28 + i] = waves[wave][i];
		for (int s = 0; s < 6; s++) { const int n = bank_ * 6 + s; const uint32_t q = 0x3c8 + 1060 * (n % 30) + n / 30; for (int i = 0; i < 11; i++) t[37 + s * 11 + i] = n == number && !own ? t[5 + i] : m.ram[q + 2 * (498 + i)]; }
		for (int i = 0; i < NTEXT; i++) { const int c = uint8_t(t[i]) - 32; txt_[i] = (c >= 0 && c < 64 ? c : 0) | ((i >= 16 && i < 28 && c > 0) || (i >= 37 && !own && (i - 37) / 11 == number - bank_ * 6) ? 64 : 0); }
	}
	void tellEdits(double t) {    // worker
		const auto put = [&](int i, float v) { if (t - touched_[i - P_EDIT] > .3 && std::fabs(get(i) - v) > .0005f) tell(i, v); };
		const int fx = fxType_; static_assert(P_FX == P_EDIT + NV + NG, "order");
		if (fx != shownFx_) { shownFx_ = fx; for (int k = NV + NG; k < NE; k++) touched_[k] = 0; again_ = true; }
		for (int k = 0; k < NE; k++) { if (want_[k] >= 0) continue; const Edit *e = def(k, fx); put(P_EDIT + k, !e ? 0 : k < NV + NG ? int(val_[k]) : toKnob(*e, val_[k])); }
		for (int v = 0; v < 6; v++) { put(P_UI + U_VON1 + v, voices_ >> v & 1); put(P_VWAVE + v, int(vwave_[v])); }
		if (want_[VSTAT] < 0) put(P_UI + U_VSTAT, voices_ >> voice_ & 1);
		put(P_UI + U_BANK, bank_); { const int n = number_ - bank_ * 6; if (select_ < 0) put(P_UI + U_TILE, n >= 0 && n < 6 ? n : 6); }
		{ const int q = perf_.exchange(-1); if (q >= 0) { level_[0] = q; level_[1] = 64; tell(P_UI + U_TIMBRE, q); tell(P_UI + U_RELEASE, 64); } }
		put(P_UI + U_FXCOUNT, FXPAGES[mpc::clamp(fx, 0, 21)].n);
		if (close_.exchange(false) && getInt(P_UI + U_OPEN)) tell(P_UI + U_OPEN, 0);
		for (int b = 0; b < 2; b++) if (tapped_[b] && t - touched_[P_UI + U_PREV + b - P_EDIT] > .15) { tapped_[b] = 0; tell(P_UI + U_PREV + b, 0); }
		for (int i = 0; i < NTEXT && !quit_; i++) if (getInt(P_TEXT + i) != txt_[i]) tell(P_TEXT + i, txt_[i]);
		if (again_) { again_ = false; requestDisplayUpdate(); }    // the same knob now means something else
	}
	int shownFx_ = -1; bool again_ = false;

	// ---- favourites -------------------------------------------------------------------------------------------------------
	Favourites &favs_ = Favourites::shared(); int seenFavs_ = -1, shownFav_ = 0, lastProgram_ = 0; double flashUntil_ = 0; int flash_ = 0;
	std::atomic<int> keys_[TAPS], pick_{ 0 }, fav_{ 0 }; std::atomic<unsigned> keyW_{ 0 }; unsigned keyR_ = 0; std::atomic<double> keyAt_[K_KEYS + NKEYS], ignoreUntil_{ 0 };
	std::atomic<bool> kbOpen_{ false }, left_{ false }; bool add_ = false, fresh_ = false; std::string typed_; uint8_t taken_[Favourites::SIZE] = {};
	uint8_t loadData_[Favourites::SIZE] = {}; char favName_[11] = {}; std::atomic<int> load_{ 0 }; int loadFav_ = 0, loadTries_ = 0; int64_t loadAt_ = 0, loadEnd_ = 0; uint32_t favAt_ = 0, soundAt_ = 0;    // with mu_

	static int keyParam(int k) { return k < K_KEYS ? P_FAV + k : P_KEYS + k - K_KEYS; }
	void tapped(int i, bool on) {    // any thread
		if (i == P_FAV + 3) { if (!on) kbOpen_ = false; return; }    // CANCEL
		const int k = i >= P_KEYS ? i - P_KEYS + K_KEYS : i - P_FAV; if (!on || k < 0 || (k >= K_KEYS && i < P_KEYS)) return;
		const double t = now(); if (t - keyAt_[k] < .15) return;    // the MPC can report one tap twice
		keyAt_[k] = t; keys_[keyW_.fetch_add(1) % TAPS] = k;
	}
	void namePrograms() { seenFavs_ = favs_.generation; for (int i = 0; i < FAVS; i++) { const std::string n = favs_.name(i); programs_[i + 1].name = std::to_string(i + 1) + " " + (n.empty() ? "--" : n); } }

	// audio thread: a favourite goes in as the VFX's own program dump. It lands in the edit buffer (the sixty sounds stay as they are) and opens the WRITE page, so EXIT follows.
	bool loading(Machine &m, uint32_t p) {
		const auto ms = [this](double t) { return int64_t(t * rate_ / 1000); };
		if (clock_ < loadAt_) return true;
		const bool page = strstr(m.panel.text[1], "*EXIT*");
		if (load_ == 1) {
			if (!m.midiIn.empty() || clock_ < quiet_) return true;
			for (auto &w : want_) w = -1;
			for (int b : { 0xf0, 0x0f, 5, 0, 0, 2 }) m.midi(b);
			for (uint8_t b : loadData_) { m.midi(b >> 4); m.midi(b & 15); }
			m.midi(0xf7); load_ = 2; loadAt_ = clock_ + ms(350); loadEnd_ = clock_ + ms(2500); return true;
		}
		if (load_ == 2) {
			bool same = page && p == EDITED; for (int i = 0; i < Favourites::SIZE && same; i++) same = m.rd8(p + 2 * i) == loadData_[i];
			if (same) { fav_ = loadFav_; favAt_ = p; memcpy(favName_, loadData_ + Favourites::NAME, 11); perf_ = loadData_[517] & 127; load_ = 3; loadTries_ = 0; }
			else { if (clock_ > loadEnd_) load_ = ++loadTries_ < 3 ? 1 : 0; return true; }    // deaf while an effect loads: again
		}
		if (!page || ++loadTries_ > 6) { load_ = 0; return false; }
		taps_[tapW_.fetch_add(1) % TAPS] = EXIT; loadAt_ = clock_ + ms(300); return true;
	}
	void pickFavourite(int n) {    // worker
		shownFav_ = -1; uint8_t d[Favourites::SIZE]; if (!favs_.get(n - 1, d)) return;    // -1: afterwards the menu shows what is really there, also for an empty line
		std::lock_guard<std::mutex> g(mu_); memcpy(loadData_, d, sizeof d); loadFav_ = n; loadTries_ = 0; loadAt_ = 0; load_ = 1; select_ = -1; step_ = 0;
	}
	bool takeSound() {    // worker: the sound as it is now, once every edit has arrived
		for (auto &w : want_) if (w >= 0) return false;
		std::lock_guard<std::mutex> g(mu_); uint32_t p; if (load_ || !engine_ || !sound(engine_->m, p)) return false;
		for (int i = 0; i < Favourites::SIZE; i++) taken_[i] = engine_->m.rd8(p + 2 * i);
		typed_ = Favourites::trimmed(fav_ ? (const uint8_t *)favName_ : taken_ + Favourites::NAME); return true;
	}
	void flash(int what, double t) { flash_ = what; flashUntil_ = t + 2; }
	void save(double t) {
		kbOpen_ = false; while (!typed_.empty() && typed_.back() == ' ') typed_.pop_back();
		if (typed_.empty()) typed_ = "FAVOURITE";
		const int cur = fav_, slot = cur && favs_.name(cur - 1) == typed_ ? cur - 1 : favs_.free();    // the favourite in use under its own name: replaced
		if (slot < 0) { flash(FAV_FULL, t); return; }
		for (int i = 0; i < 11; i++) taken_[Favourites::NAME + i] = i < int(typed_.size()) ? typed_[i] : ' ';
		if (!favs_.put(slot, taken_)) { flash(FAV_ERROR, t); return; }
		std::lock_guard<std::mutex> g(mu_); uint32_t p; if (!engine_ || !sound(engine_->m, p)) return;
		memcpy(favName_, taken_ + Favourites::NAME, 11); favAt_ = p; fav_ = slot + 1;
	}
	void key(int k, double t) {
		if (k == K_ADD) { if (favs_.free() < 0 && !fav_) flash(FAV_FULL, t); else add_ = true; return; }
		if (k == K_DEL) { const int n = fav_; if (!n) return; if (favs_.put(n - 1, nullptr)) fav_ = 0; else flash(FAV_ERROR, t); return; }
		if (!kbOpen_) return;
		k -= K_KEYS; const int chars = sizeof KEYCAPS - 1;
		if (k == chars + 2) { save(t); return; }
		if (k == chars + 1) { if (!typed_.empty()) typed_.pop_back(); fresh_ = false; return; }
		if (fresh_) { typed_.clear(); fresh_ = false; }    // the first letter replaces the name offered
		if (typed_.size() < 11) typed_ += k < chars ? KEYCAPS[k] : ' ';
	}
	void watchProgram(double t) {    // worker, also while starting: a preset chosen together with a new track waits for the synth
		const int n = currentProgram(); if (n == lastProgram_) return;
		lastProgram_ = n; if (n > 0 && t >= ignoreUntil_) pick_ = n;
	}
	void tellFavourites(double t) {
		if (const int n = pick_.exchange(0)) pickFavourite(n);
		for (int k; (k = keys_[keyR_ % TAPS].exchange(-1)) >= 0; keyR_++) key(k, t);
		if (add_ && takeSound()) { add_ = false; fresh_ = true; kbOpen_ = true; }
		if (left_.exchange(false) && currentProgram_) shownFav_ = -1;    // the menu still named the favourite a project was saved with
		const int f = fav_;
		if (f != shownFav_ && !load_) { shownFav_ = f; currentProgram_ = lastProgram_ = f; again_ = true; }    // the PRESET menu follows
		if (favs_.generation != seenFavs_) { namePrograms(); again_ = true; }
		const int shown = t < flashUntil_ ? flash_ : f; if (getInt(P_FAV + 2) != shown) tell(P_FAV + 2, shown);
		for (int i = 0; i < 11; i++) { const int c = i < int(typed_.size()) ? typed_[i] - 32 : 0, w = c >= 0 && c < 64 ? c | (fresh_ ? c ? 64 : 0 : i == int(typed_.size()) ? 64 : 0) : 0; if (getInt(P_KBNAME + i) != w) tell(P_KBNAME + i, w); }
		if (getInt(P_FAV + 3) != int(kbOpen_)) tell(P_FAV + 3, kbOpen_);
		for (int k = 0; k < K_KEYS + NKEYS; k++) if (getBool(keyParam(k)) && t - keyAt_[k] > .1) tell(keyParam(k), 0);
	}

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
			publish(e->m.panel); forget(); readBack(e->m, true); engine_ = std::move(e); return true;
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
			watchProgram(t); if (ready) { tellFavourites(t); tellEdits(t); }
			nap(25);
		}
	}
};
MPC_PLUGIN_ENTRY(VfxPlugin)
