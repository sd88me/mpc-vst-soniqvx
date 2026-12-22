// Restoring a snapshot must not change what the machine does next. usage: after_restore <romdir>
#include "../src/engine/machine.h"
#include <cstdio>
static Machine *m; static void run(double ms) { m->enter(); for (int n = ms * 29.762; n--;) { int32_t l, r; m->tick(l, r); } m->leave(); }
int main(int, char **v) {
	std::string e; int bad = 0;
	for (int idle : { 0, 24, 100, 1000 }) for (int own = 0; own < 2; own++) {
		std::vector<uint8_t> s; std::string page[2]; int64_t t[2];
		m = new Machine; if (!m->load(Machine::VFX, v[1], e)) return puts(e.c_str());
		m->reset(); run(4000); m->panel.button(53, true); run(80); m->panel.button(53, false); run(250 + idle); m->save(s);
		for (int k = 0; k < 2; k++) {
			if (k) { if (!own) { m = new Machine; m->load(Machine::VFX, v[1], e); } if (!m->restore(s.data(), s.size())) return puts("refused"); }
			m->panel.button(15, true); run(80); m->panel.button(15, false); run(250); page[k] = m->panel.text[0]; t[k] = m->now;
		}
		const bool ok = page[0] == page[1]; bad += !ok; printf("%s idle %d own %d |%s|%s| %lld\n", ok ? "ok" : "DIFFERENT", idle, own, page[0].c_str(), page[1].c_str(), (long long)(t[1] - t[0]));
	}
	puts(bad ? "FAILED" : "PASSED"); return bad;
}
