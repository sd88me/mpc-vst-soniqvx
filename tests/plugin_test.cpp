// Drives the built .so as the MPC does. usage: VFX_ROMS=<dir> plugin_test <vfx.so> <empty dir>
#include "mpc_vst2_abi.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <thread>
#include <vector>
static std::atomic<int> told{ 0 };
static VstIntPtr host(AEffect *e, VstInt32 op, VstInt32 i, VstIntPtr, void *, float v) { if (op == audioMasterVersion) return 2400; if (op == audioMasterAutomate) { told++; e->setParameter(e, i, v); } return 0; }
using Entry = AEffect *(*)(audioMasterCallback);
static Entry entry;
struct Plug {
	AEffect *e; float l[128], r[128]; float peak = 0; double worst = 0, sum = 0; int blocks = 0, late = 0;
	Plug() { e = entry(host); d(effOpen); e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100); d(effSetBlockSize, 0, 128); d(effMainsChanged, 0, 1); }
	~Plug() { d(effMainsChanged); d(effClose); }
	VstIntPtr d(int op, int i = 0, VstIntPtr v = 0, void *p = nullptr) { return e->dispatcher(e, op, i, v, p, 0); }
	void run(double sec) { for (int n = sec * 44100 / 128; n--;) { float *o[2] = { l, r }; const auto t = std::chrono::steady_clock::now(); e->processReplacing(e, nullptr, o, 128);
		const double u = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); worst = std::max(worst, u); sum += u; blocks++; late += u > .002;
		for (float x : l) peak = std::max(peak, std::fabs(x)); std::this_thread::sleep_for(std::chrono::microseconds(2902)); } }
	void midi(int a, int b, int c) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = a; m.midiData[1] = b; m.midiData[2] = c; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent *)&m; d(effProcessEvents, 0, 0, &ev); float *o[2] = { l, r }; e->processReplacing(e, nullptr, o, 128); }
	void tap(int b) { e->setParameter(e, 2 + b, 1); run(.35); }
	std::string line(int r) { std::string s; for (int i = 0; i < 40; i++) s += char(32 + (int(std::lround(e->getParameter(e, 66 + r * 40 + i) * 127)) & 63)); return s; }
	std::string all() {    // display and lamps over a full blink: everything that is ever lit
		std::string a = line(0) + line(1) + lamps(); for (int k = 0; k < 9; k++) { run(.1); const std::string b = line(0) + line(1) + lamps(); for (size_t i = 0; i < a.size(); i++) a[i] = std::max(a[i], b[i]); } return a; }
	std::string lamps() { std::string s; for (int i = 0; i < 16; i++) s += e->getParameter(e, 146 + i) > .5 ? '1' : '0'; return s; }
	void show(const char *w) { printf("%-22s|%s|\n%22s|%s| lamps %s\n", w, line(0).c_str(), "", line(1).c_str(), lamps().c_str()); }
	std::vector<char> save() { void *p = nullptr; const auto n = d(effGetChunk, 0, 0, &p); return { (char *)p, (char *)p + n }; }
};
static int fails = 0; static void check(bool ok, const char *w) { printf("%s %s\n", ok ? "ok  " : "FAIL", w); fails += !ok; }
int main(int, char **v) {
	void *h = dlopen(v[1], RTLD_NOW); if (!h) { puts(dlerror()); return 1; } entry = (Entry)dlsym(h, "VSTPluginMain");
	const std::string roms = getenv("VFX_ROMS");
	setenv("VFX_ROMS", v[2], 1); { Plug p; p.run(.4); p.show("no roms"); check(p.line(0).find("MISSING") != std::string::npos && p.peak == 0, "missing ROMs are named, no sound"); }
	setenv("VFX_ROMS", roms.c_str(), 1);
	std::vector<char> st; std::string all;
	{ Plug p; auto early = p.save(); p.run(4); p.show("booted"); check(p.line(0).find("INT") == 0 || p.line(1).size(), "booted");
	  p.tap(54); p.show("PRESETS"); const std::string a = p.line(0); p.tap(57); p.show("bank 2"); check(a != p.line(0), "bank button changes the page"); p.tap(43); p.show("soft top right");
	  p.peak = 0; for (int k : { 48, 55, 60, 64 }) p.midi(0x93, k, 100); p.run(1.2); const float loud = p.peak; for (int k : { 48, 55, 60, 64 }) p.midi(0x83, k, 0); p.run(4); p.peak = 0; p.run(.5); printf("chord peak %.3f, 4 s after release %.4f\n", loud, p.peak); check(loud > .05 && p.peak < loud / 10, "notes sound on another MIDI channel, and stop");
	  p.midi(0x90, 60, 100); p.run(.4); p.d(effMainsChanged, 0, 0); p.d(effMainsChanged, 0, 1); p.run(4); p.peak = 0; p.run(.3); check(p.peak < loud / 10, "no hanging note after a reset");
	  all = p.all(); st = p.save(); printf("  [%s]\n", all.c_str()); printf("state %zu bytes; block average %.2f ms, worst %.2f ms of 2.90 (%d blocks over 2 ms)\n", st.size(), 1000 * p.sum / p.blocks, 1000 * p.worst, p.late); }
	{ Plug p; p.d(effSetChunk, 0, st.size(), st.data()); auto back = p.save(); p.run(1.2); p.show("project reopened"); check(p.all() == all, "a project loaded before start-up comes back"); check(back.size() > 20000, "a save before start-up keeps the project's sound");
	  p.tap(53); p.show("SOUNDS"); check(p.all() != all, "still alive"); p.d(effSetChunk, 0, st.size(), st.data()); p.run(.4); check(p.all() == all, "a load while running comes back"); p.peak = 0; p.midi(0x90, 60, 100); p.run(1); check(p.peak > .02, "and plays");
	  st[st.size() / 2] ^= 5; p.d(effSetChunk, 0, st.size(), st.data()); p.d(effSetChunk, 0, 40, st.data()); p.run(.2); check(p.all() == all, "a damaged state is ignored"); }
	{ std::vector<Plug *> q; for (int i = 0; i < 3; i++) q.push_back(new Plug); for (auto *p : q) delete p; check(true, "three at once, closed while starting"); }
	printf("%s (%d host notifications)\n", fails ? "FAILED" : "PASSED", told.load()); return fails;
}
