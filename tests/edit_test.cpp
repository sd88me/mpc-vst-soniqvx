// The editor through the built .so. usage: VFX_ROMS=<dir> edit_test <vfx.so> voices|effects|sounds|favourites|full
#include "mpc_vst2_abi.h"
#include "../src/edit_params.h"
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
#include <unistd.h>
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

struct Ed : Plug {
	float n(int i) { return e->getParameter(e, i); }
	void put(int i, float x) { e->setParameter(e, i, x); }
	int val(int k) { const Edit &d = EDITS[k]; return d.lo + int(std::lround(n(P_EDIT + k) * (d.hi - d.lo))); }
	void edit(int k, int v) { const Edit &d = EDITS[k]; put(P_EDIT + k, float(v - d.lo) / (d.hi - d.lo)); }
	void ui(int u, float v, float top) { put(P_UI + u, v / top); }
	std::string text(int at, int c) { std::string s; for (int i = 0; i < c; i++) s += char(32 + (int(std::lround(n(P_TEXT + at + i) * 127)) & 63)); return s; }
	std::string label(int i) { char b[256] = {}; d(effGetParamDisplay, i, 0, b); return b; }
	int find(const char *id) { for (int k = 0; k < NV + NG; k++) if (!strcmp(EDITS[k].id, id)) return k; abort(); }
};
static int value(int k, int salt) { const Edit &d = EDITS[k]; return d.lo + (k * 37 + salt * 53 + 11) % (d.hi - d.lo + 1); }
static bool skip(const char *id, int cls) {    // settings that belong to another wave class share bytes; class and wave move together
	const bool sample = cls < 6, trans = cls == 6, multi = cls == 9; const std::string s = id;
	if (s == "wclass" || s == "wave" || s == "fxtype") return true;
	if (s == "wstart" || s == "wvel" || s == "wdir") return !sample;
	if (s[0] == 't' && s != "tile") return !trans;
	if (s == "mstart" || s == "mlen" || s == "mdir") return !multi;
	return false;
}
int main(int, char **v) {
	const std::string favs = std::string("build/favs-") + v[2] + ".dat"; setenv("VFX_FAVS", favs.c_str(), 1); if (!getenv("VFX_KEEP")) remove(favs.c_str());    // never the user's own
	void *h = dlopen(v[1], RTLD_NOW); if (!h) { puts(dlerror()); return 1; } entry = (Entry)dlsym(h, "VSTPluginMain"); const std::string what = getenv("VFX_KEEP") ? "last" : v[2];
	Ed p; p.run(3); if (p.text(0, 4) != "INT0") p.run(3);
	const int WAVE = p.find("wave"), CLASS = p.find("wclass"), FX = p.find("fxtype");
	if (what == "voices") {
		const int waves[6] = { 3, 65, 108, 40, 90, 20 }, cls[6] = { 0, 6, 9, 4, 7, 1 }; int bad = 0;
		const auto look = [&](int voice, const char *when) { for (int k = 0; k < NV; k++) { if (skip(EDITS[k].id, cls[voice])) continue; std::string id = EDITS[k].id; int w = value(k, voice); if (id == "oct" && when[0] != 's') continue; if (id == "semi" && when[0] != 's') { if (p.val(k) + 12 * p.val(k - 1) != 12 * (voice - 2) + 5 - 2 * voice) { bad++; puts("  pitch"); } continue; } if (id == "mstart") w = 100; if (id == "mlen") w = 60; if (id == "oct" && 1) w = voice - 2; if (id == "semi") w = 5 - 2 * voice; if (p.val(k) != w) { bad++; printf("  %s: voice %d %s is %d, wanted %d\n", when, voice + 1, EDITS[k].id, p.val(k), w); } } if (p.val(WAVE) != waves[voice] || p.val(CLASS) != cls[voice]) { bad++; printf("  %s: voice %d wave %d class %d\n", when, voice + 1, p.val(WAVE), p.val(CLASS)); } };
		for (int voice = 0; voice < 6; voice++) {
			p.ui(U_VOICE, voice, 5); p.run(.5); p.edit(WAVE, waves[voice]); p.run(.3);
			for (int k = 0; k < NV; k++) if (!skip(EDITS[k].id, cls[voice])) { std::string id = EDITS[k].id; p.edit(k, id == "mstart" ? 100 : id == "mlen" ? 60 : id == "oct" ? voice - 2 : id == "semi" ? 5 - 2 * voice : value(k, voice)); }
			p.run(2); look(voice, "set");
		}
		check(!bad, "every voice setting lands on the voice that was selected"); bad = 0;
		for (int voice : { 4, 1 }) { p.ui(U_VOICE, voice, 5); p.run(.6); look(voice, "again"); printf("  [%s]\n", p.text(0, 37).c_str()); } check(!bad, "and is shown when the voice is selected again"); bad = 0;
		auto st = p.save(); p.ui(U_VOICE, 1, 5); p.edit(p.find("f1cut"), 1); p.run(.6); p.d(effSetChunk, 0, st.size(), st.data()); p.run(.8); look(1, "reopened"); check(!bad, "a saved project brings them back"); bad = 0;
		{ Ed q; q.d(effSetChunk, 0, st.size(), st.data()); q.run(1.5); for (int k = 0; k < NV + NG; k++) bad += q.val(k) != p.val(k); check(!bad && q.text(0, 37) == p.text(0, 37), "also in a new instance"); }
		p.ui(U_VOICE, 0, 5); p.run(.6); p.tap(15); const std::string a = p.line(0), b = p.line(1); char cut[8]; snprintf(cut, sizeof cut, "%03d", p.val(p.find("f1cut"))); p.show("the VFX's own page"); check(a.find(std::string("CUTOFF=") + cut) != std::string::npos, "the VFX's own page shows the same cutoff");
		const std::string lab = p.label(P_EDIT + p.find("f1amt")); check(b.find("MODAMT=" + std::string(lab.size() < 3 ? lab.substr(0, 1) + "0" + lab.substr(1) : lab)) != std::string::npos, "and the same number as the knob"); printf("  knob says %s\n", lab.c_str());
	} else if (what == "favourites") {
		const auto key = [&](Ed &q, const std::string &w) { for (char c : w) { const int k = c == ' ' ? NKEYS - 3 : c == '<' ? NKEYS - 2 : c == '!' ? NKEYS - 1 : int(strchr(KEYCAPS, c) - KEYCAPS); q.put(P_KEYS + k, 1); q.run(.2); } };
		const auto tapp = [&](Ed &q, int i, double t) { q.put(P_FAV + i, 1); q.run(t); };
		const auto typed = [&](Ed &q) { std::string s; for (int i = 0; i < 11; i++) s += char(32 + (int(std::lround(q.n(P_KBNAME + i) * 127)) & 63)); return s; };
		const auto prog = [&](Ed &q, int i) { char b[64] = {}; q.d(effGetProgramNameIndexed, i, 0, b); return std::string(b); };
		const auto sound = [&](Ed &q, int n) { q.ui(U_BANK, n / 6, 9); q.run(.2); q.ui(U_TILE, n % 6, 6); q.run(.6); };
		const auto all = [&](Ed &q) { std::vector<int> r; for (int s = 0; s < 6; s++) { q.ui(U_VOICE, s, 5); q.run(.5); for (int k = 0; k < NV; k++) r.push_back(q.val(k)); } for (int k = NV; k < NV + NG; k++) r.push_back(q.val(k)); q.ui(U_VOICE, 0, 5); q.run(.4); return r; };
		const int cut = p.find("f1cut"); check(p.e->numPrograms == 65 && prog(p, 0) == "Current Sound" && prog(p, 1) == "1 --", "an empty PRESET menu");
		sound(p, 8); p.edit(cut, 33); p.edit(FX, 10); p.run(1.4); const auto a = all(p);
		tapp(p, 0, .4); check(p.n(P_FAV + 3) > .5 && typed(p) == "ALTO-SAX   ", "+FAV opens the keyboard on the sound's name"); key(p, "MY SAX 2X<"); check(typed(p) == "MY SAX 2   ", "typing replaces it"); key(p, "!"); p.run(.4);
		check(p.n(P_FAV + 3) < .5 && prog(p, 1) == "1 MY SAX 2" && p.d(effGetProgram) == 1 && p.label(P_FAV + 2) == "1  MY SAX 2", "SAVE puts it in the PRESET menu"); check(p.text(0, 16) == "FAV  MY SAX 2   ", "and the display names it"); check(a[0 * NV + cut] == 33, "with the edit");
		sound(p, 8); check(p.text(0, 16) == "INT1   ALTO-SAX " && p.val(cut) != 33 && p.d(effGetProgram) == 0 && p.label(P_FAV + 2) == "NONE", "the VFX's own sound is untouched, the menu shows the current sound"); const std::string names = p.text(37, 66);
		sound(p, 20); p.d(effSetProgram, 0, 1); p.run(2); check(p.text(0, 16) == "FAV  MY SAX 2   " && all(p) == a, "picked in the menu: every setting is back"); check(std::lround(p.n(P_UI + U_TILE) * 6) == 6, "no tile is lit"); p.show("panel after a load");
		check(p.all().find("*EXIT*") == std::string::npos, "the VFX has left its WRITE page"); p.peak = 0; p.midi(0x90, 60, 100); p.run(.6); p.midi(0x80, 60, 0); check(p.peak > .02, "it sounds");
		sound(p, 20); check(p.text(5, 11).find("STRUM") != std::string::npos, "the sound left is one tap away"); p.d(effSetProgram, 0, 1); p.run(1.5); check(p.text(0, 5) == "FAV  ", "the same favourite again"); p.ui(U_NEXT, 1, 1); p.run(.6); check(p.text(0, 4) == "INT3" && std::lround(p.n(P_UI + U_TILE) * 6) == 3, "next goes on from the last sound");
		tapp(p, 0, .4); p.put(P_FAV + 3, 0); p.run(.3); check(p.n(P_FAV + 3) < .5 && prog(p, 2) == "2 --", "CANCEL saves nothing"); p.d(effSetProgram, 0, 9); p.run(.4); check(p.d(effGetProgram) == 0 && p.text(0, 4) == "INT3", "an empty line changes nothing");
		tapp(p, 0, .4); key(p, "TWO!"); p.run(.4); p.edit(cut, 77); p.run(.6); tapp(p, 0, .4); key(p, "!"); p.run(.4); check(prog(p, 2) == "2 TWO" && prog(p, 3) == "3 --", "saved again under its name: replaced, not doubled");
		p.d(effSetProgram, 0, 1); p.run(1.5); p.d(effSetProgram, 0, 2); p.run(1.5); check(p.val(cut) == 77 && p.text(0, 8) == "FAV  TWO", "from one favourite to another");
		for (int k = 0; k < 40; k++) { p.midi(0x90, 48 + k % 24, 90); p.run(.01); if (k == 5) p.d(effSetProgram, 0, 1); p.midi(0x80, 48 + k % 24, 0); } p.run(2); check(p.text(0, 16) == "FAV  MY SAX 2   " && all(p) == a, "loads while notes are played"); p.peak = 0; p.run(3); p.peak = 0; p.run(.5); printf("  level after the notes: %.4f\n", p.peak); check(p.peak < .01, "and no note hangs");
		auto st = p.save(); { Ed q; q.d(effSetChunk, 0, st.size(), st.data()); q.d(effSetProgram, 0, 2); q.run(3); check(q.text(5, 8) == p.text(5, 8) || q.text(5, 8) == "ALTO-SAX" , "a project opens with its own sound, whatever the menu says"); check(all(q) == a, "setting for setting"); check(prog(q, 2) == "2 TWO", "another instance lists the same favourites");
			tapp(q, 0, .4); key(q, "THREE!"); q.run(.4); p.run(.2); check(prog(p, 3) == "3 THREE", "and shares new ones"); }
		{ Ed q; q.d(effSetChunk, 0, st.size(), st.data()); q.d(effSetProgram, 0, 1); q.run(3); check(q.d(effGetProgram) == 1, "the menu keeps the name the project was saved with"); sound(q, 8); check(q.d(effGetProgram) == 0, "until another sound is chosen"); q.d(effSetProgram, 0, 1); q.run(1.5); check(q.text(0, 8) == "FAV  MY ", "and the favourite can be picked again"); }
		{ Ed q; q.d(effSetProgram, 0, 2); q.run(4); check(q.text(0, 8) == "FAV  TWO" && q.val(cut) == 77, "a favourite chosen while the synth is still starting"); tapp(q, 1, .4); check(prog(q, 2) == "2 --" && q.label(P_FAV + 2) == "NONE" && q.val(cut) == 77, "-FAV removes the one in use, the sound stays"); }
		p.run(.2); FILE *f = fopen(favs.c_str(), "rb"); fseek(f, 0, SEEK_END); check(ftell(f) == 8 + 64 * 531, "the file is whole"); fclose(f);
		sound(p, 8); check(p.text(37, 66) == names, "the sixty sounds are as they were");
	} else if (what == "full") {    // one saved here, 62 copies of it put in the file, then a new process
		p.put(P_FAV, 1); p.run(.4); p.put(P_KEYS + NKEYS - 1, 1); p.run(.4); std::vector<char> d(8 + 64 * 531); FILE *f = fopen(favs.c_str(), "rb"); const bool ok = fread(d.data(), 1, d.size(), f) == d.size(); fclose(f); check(ok && d[8] == 1, "one saved");
		for (int i = 1; i < 63; i++) memcpy(&d[8 + i * 531], &d[8], 531);
		f = fopen(favs.c_str(), "wb"); fwrite(d.data(), 1, d.size(), f); fclose(f); fflush(stdout); setenv("VFX_KEEP", "1", 1); execl(v[0], v[0], v[1], "full", "2", nullptr); return 1;
	} else if (what == "last") {
		const auto prog = [&](int i) { char b[64] = {}; p.d(effGetProgramNameIndexed, i, 0, b); return std::string(b); };
		check(prog(63).size() > 5 && prog(64) == "64 --", "63 read back from the file"); p.put(P_FAV, 1); p.run(.4); p.put(P_KEYS, 1); p.run(.2); p.put(P_KEYS + NKEYS - 1, 1); p.run(.4); check(prog(64) == "64 1", "64 fit"); p.ui(U_NEXT, 1, 1); p.run(.6); p.put(P_FAV, 1); p.run(.4); check(p.label(P_FAV + 2) == "ALL 64 IN USE" && p.n(P_FAV + 3) < .5, "a full list says so");
	} else if (what == "patches") {    // our four patch keys against the VFX's own PATCH SELECT page
		p.tap(26); p.run(.4); for (int i : { 0, 1, 2, 3 }) { p.ui(U_PATCH, i, 3); p.run(.8); std::string m, u[2]; for (int k = 0; k < 6; k++) m += p.n(P_UI + U_VON1 + k) > .5 ? '1' : '0';
			for (int r = 0; r < 2; r++) for (int c = 0; c < 40; c++) u[r] += std::lround(p.n(66 + r * 40 + c) * 127) & 64 ? '_' : ' '; printf("key %d, voices %s\n  |%s|\n  |%s|\n  |%s|\n  |%s|\n", i, m.c_str(), p.line(0).c_str(), u[0].c_str(), p.line(1).c_str(), u[1].c_str()); }
	} else if (what == "dump") {    // values for tools/preview.py: edit_test <so> dump <sound> <voice>
		p.ui(U_BANK, atoi(v[3]) / 6, 9); p.run(.3); p.ui(U_TILE, atoi(v[3]) % 6, 6); p.run(.4); p.ui(U_VOICE, atoi(v[4]), 5); p.run(.8); FILE *f = fopen("build/values.txt", "w"); for (int i = 0; i < P_END; i++) fprintf(f, "%d\t%f\t%s\n", i, p.n(i), p.label(i).c_str()); fclose(f);
	} else if (what == "fxdebug") {
		for (int t : { 0, 4, 10 }) { p.edit(FX, t); for (int i = 0; i < 6; i++) { p.run(.25); printf("want %d: type %d, count %.2f (%d), knobs", t, p.val(FX), p.n(P_UI + U_FXCOUNT) * FXK, FXPAGES[t].n); for (int k = 0; k < FXK; k++) printf(" %s", p.label(P_FX + k).c_str()); puts(""); } }
	} else if (what == "effects") {
		int bad = 0, n = 0; for (int t = 0; t < 22; t++) {
			p.edit(FX, t); p.run(1.3); if (p.val(FX) != t || std::lround(p.n(P_UI + U_FXCOUNT) * FXK) != FXPAGES[t].n) { bad++; printf("  effect %d not selected\n", t); }
			const auto f = [&](int k) { const Edit &e = FXPAGES[t].e[k]; return e.lo + (k * 41 + t * 7 + 13) % (e.hi - e.lo + 1); };
			for (int k = 0; k < FXPAGES[t].n; k++) { const Edit &e = FXPAGES[t].e[k]; p.put(P_FX + k, float(f(k) - e.lo) / (e.hi - e.lo)); } p.run(.75);
			for (int k = 0; k < FXPAGES[t].n; k++, n++) { const Edit &e = FXPAGES[t].e[k]; const int g = e.lo + int(std::lround(p.n(P_FX + k) * (e.hi - e.lo))); if (g != f(k)) { bad++; printf("  effect %d %s is %d, wanted %d\n", t, e.name, g, f(k)); } }
		}
		printf("  %d effect settings\n", n); check(!bad, "every effect keeps every one of its settings"); p.edit(FX, 15); p.run(1.5); p.peak = 0; for (int k : { 48, 60, 67 }) p.midi(0x90, k, 100); p.run(1); check(p.peak > .02, "still sounds");
	} else {
		printf("  [%s] [%s]\n", p.text(0, 28).c_str(), p.text(37, 66).c_str()); check(p.text(5, 11) == "PLAY-1-NOTE" || p.text(5, 11) == "TRANS-TINE ", "sound name");
		std::vector<std::string> seen; for (int b = 0; b < 10; b++) { p.ui(U_BANK, b, 9); p.run(.35); for (int i = 0; i < 6; i++) seen.push_back(p.text(37 + 11 * i, 11)); } check(seen[8] == "  ALTO-SAX " && seen[59] == " SUPERWAVE ", "all ten banks list their sounds");
		int bad = 0; for (int n : { 0, 8, 29, 30, 59, 13 }) { p.ui(U_BANK, n / 6, 9); p.run(.2); p.ui(U_TILE, n % 6, 6); p.run(.5); if (p.text(5, 11) != seen[n]) { bad++; printf("  sound %d shows [%s] not [%s]\n", n, p.text(0, 16).c_str(), seen[n].c_str()); } } check(!bad, "a tile selects its sound");
		p.ui(U_NEXT, 1, 1); p.run(.6); check(p.text(5, 11) == seen[14] && p.n(P_UI + U_NEXT) < .5, "next"); for (int k = 0; k < 3; k++) { p.ui(U_PREV, 1, 1); p.run(.4); } check(p.text(5, 11) == seen[11] && std::lround(p.n(P_UI + U_BANK) * 9) == 1, "previous three times, into the bank before");
		p.edit(p.find("f1cut"), 5); p.run(.5); { auto st = p.save(); Ed q; q.d(effSetChunk, 0, st.size(), st.data()); q.run(1.2); check(q.text(0, 16) == p.text(0, 16) && std::lround(q.n(P_UI + U_TILE) * 6) == 5 && std::lround(p.n(P_UI + U_TILE) * 6) == 5, "an edited sound keeps its number, also in a saved project"); }
		p.ui(U_NEXT, 1, 1); p.run(.6); check(p.text(5, 11) == seen[12], "next after an edit"); p.ui(U_PREV, 1, 1); p.run(.6); check(p.text(5, 11) == seen[11] && p.val(p.find("f1cut")) != 5, "and back: the unsaved edit is gone, as on the VFX");
		const int on = std::lround(p.n(P_UI + U_VSTAT)); p.ui(U_VSTAT, !on, 1); p.run(.6); check(std::lround(p.n(P_UI + U_VON1)) == !on && std::lround(p.n(P_UI + U_VSTAT)) == !on, "voice on / off");
		std::string m; for (int i = 0; i < 4; i++) { p.ui(U_PATCH, i, 3); p.run(.5); for (int k = 0; k < 6; k++) m += p.n(P_UI + U_VON1 + k) > .5 ? '1' : '0'; m += ' '; } printf("  voices per patch: %s\n", m.c_str()); check(m.substr(0, 6) != m.substr(7, 6), "patch select changes the voices shown");
		p.ui(U_OPEN, 7, LISTS); p.run(.1); p.edit(p.find("f1src"), 5); p.run(.3); check(p.n(P_UI + U_OPEN) < .01 && p.label(P_EDIT + p.find("f1src")) == "VELOCITY", "a pick closes its list");
		const int c = p.find("f1cut"); p.midi(0x90, 60, 100); int far = 0; for (int x = 0; x < 128; x++) { p.edit(c, x); p.run(.012); far = std::max(far, std::abs(p.val(c) - x)); } p.run(.5); check(far == 0 && p.val(c) == 127, "a knob in motion is never pulled back");
		const int before = told; p.run(2); printf("  %d notifications in 2 idle seconds\n", told - before); check(told - before < 5, "quiet when nothing moves");
	}
	printf("%s %s; block average %.2f ms, worst %.2f\n", fails ? "FAILED" : "PASSED", what.c_str(), 1000 * p.sum / p.blocks, 1000 * p.worst); return fails;
}
