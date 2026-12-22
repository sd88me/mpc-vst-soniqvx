// license:BSD-3-Clause
#include "machine.h"
#include <cstdio>
extern "C" {
#include "../../third_party/Musashi/m68k.h"
}

#include <mutex>
// Musashi's state is per thread; a machine is only "in" a thread between enter() and leave()
static thread_local Machine *cur __attribute__((tls_model("initial-exec")));
static void cpuInit() { static std::mutex m; std::lock_guard<std::mutex> l(m); m68k_init(); }    // builds shared tables the first time

extern "C" {
unsigned m68k_read_memory_8(unsigned a) { return cur->rd8(a & 0xffffff); }
unsigned m68k_read_memory_16(unsigned a) { return cur->rd16(a & 0xffffff); }
unsigned m68k_read_memory_32(unsigned a) { return (cur->rd16(a & 0xffffff) << 16) | cur->rd16((a + 2) & 0xffffff); }
void m68k_write_memory_8(unsigned a, unsigned d) { cur->wr8(a & 0xffffff, d & 0xff); }
void m68k_write_memory_16(unsigned a, unsigned d) { cur->wr16(a & 0xffffff, d & 0xffff); }
void m68k_write_memory_32(unsigned a, unsigned d) { cur->wr16(a & 0xffffff, d >> 16); cur->wr16((a + 2) & 0xffffff, d & 0xffff); }
unsigned m68k_read_immediate_16(unsigned a) { return cur->fetch16(a & 0xffffff); }
unsigned m68k_read_immediate_32(unsigned a) { return (cur->fetch16(a & 0xffffff) << 16) | cur->fetch16((a + 2) & 0xffffff); }
unsigned m68k_read_pcrelative_8(unsigned a) { return (cur->fetch16(a & 0xfffffe) >> (a & 1 ? 0 : 8)) & 0xff; }
unsigned m68k_read_pcrelative_16(unsigned a) { return cur->fetch16(a & 0xffffff); }
unsigned m68k_read_pcrelative_32(unsigned a) { return m68k_read_immediate_32(a); }
unsigned m68k_read_disassembler_8(unsigned a) { return m68k_read_pcrelative_8(a); }
unsigned m68k_read_disassembler_16(unsigned a) { return cur->fetch16(a & 0xffffff); }
unsigned m68k_read_disassembler_32(unsigned a) { return m68k_read_immediate_32(a); }
int sd1_int_ack(int level) { return cur->intAck(level); }
}

static inline unsigned be16(const uint8_t *p) { return (p[0] << 8) | p[1]; }

Machine::Machine() : ram(0x10000), seqram(0x50000), wave0(1 << 20), wave1(1 << 20), cpu(m68k_context_size()) {
	duart.host = this;
	otis.bank[0] = wave0.data(); otis.bank[1] = wave1.data();
	otis.user = this;
	otis.readPort = [](void *u) -> uint16_t { auto *m = (Machine *)u; return m->analog[m->outPort & 7]; };
}
Machine::~Machine() { if (cur == this) cur = nullptr; }
void Machine::enter() { m68k_set_context(cpu.data()); cur = this; }
void Machine::leave() { m68k_get_context(cpu.data()); cur = nullptr; }

static bool slurp(const std::string &p, std::vector<uint8_t> &v, size_t want, std::string &err) {
	FILE *f = fopen(p.c_str(), "rb");
	if (!f) { err = "missing " + p; return false; }
	v.assign(want, 0); const size_t n = fread(v.data(), 1, want, f); fclose(f);
	if (n != want) { err = "short file " + p; return false; }
	return true;
}

bool Machine::load(Model m, const std::string &d, std::string &err) {
	model = m;
	std::vector<uint8_t> lo, hi, a, b, n;
	os.assign(0x40000, 0xff);
	const bool sd = m == SD1_32;
	const size_t loN = sd ? 0x20000 : 0x10000;
	if (!slurp(d + (sd ? "/sd1_32v-v410-low.bin" : "/VFX2.3Low.BIN"), lo, loN, err) ||
	    !slurp(d + (sd ? "/sd1_32v-v410-hig.bin" : "/VFX2.3High.BIN"), hi, 0x10000, err) ||
	    !slurp(d + "/u14.bin", a, 0x80000, err) || !slurp(d + "/u15.bin", b, 0x80000, err) || !slurp(d + "/u16.bin", n, 0x80000, err)) return false;
	for (size_t i = 0; i < lo.size(); i++) os[i * 2 + 1] = lo[i];
	for (size_t i = 0; i < hi.size(); i++) os[i * 2] = hi[i];
	for (int i = 0; i < 0x80000; i++) {    // 12-bit samples: 8 bits + a nibble
		wave0[i] = int16_t((a[i] << 8) | ((n[i] & 0x0f) << 4));
		wave0[i + 0x80000] = int16_t((b[i] << 8) | (n[i] & 0xf0));
	}
	if (sd) {
		std::vector<uint8_t> x;
		if (!slurp(d + "/u38.bin", x, 0x100000, err)) return false;
		for (int i = 0; i < 0x80000; i++) wave1[i] = int16_t(x[2 * i] | (x[2 * i + 1] << 8));
		if (!slurp(d + "/u37.bin", x, 0x100000, err)) return false;
		for (int i = 0; i < 0x80000; i++) wave1[i + 0x80000] = int16_t(x[2 * i] | (x[2 * i + 1] << 8));
	}
	cpuHz = sd ? 30.47618e6 / 2 : 10e6;
	duart.cpuHz = cpuHz; duart.clockHz = sd ? 4e6 : 5e6;
	return true;
}

void Machine::reset() {
	cur = nullptr;
	otis.reset(); esp.reset(); panel.reset(); duart.reset();
	duart.setIp(1, true);    // no cartridge
	espHalted = true; now = base = sampleEnd = panelAt = midiAt = 0;
	cur = this;
	cpuInit(); m68k_set_cpu_type(M68K_CPU_TYPE_68000);
	m68k_set_irq(0);
	m68k_pulse_reset();
	leave();
}

int64_t Machine::cycleNow() const { return running ? base + m68k_cycles_run() : now; }

void Machine::lines() {
	const int lvl = duartLine ? 3 : otis.irq() ? 1 : 0;
	m68k_set_irq(lvl);
	if (running && lvl) m68k_end_timeslice();
}
int Machine::intAck(int level) { return level == 3 ? duart.s.ivr : int(M68K_INT_ACK_AUTOVECTOR); }
void Machine::duartIrq(bool on) { duartLine = on; if (cur == this) lines(); }
void Machine::duartOut(uint8_t v) { outPort = v; espHalted = v & 0x40; }
void Machine::duartTx(int ch, uint8_t b) { if (ch) panel.receive(b); else midiOut.push_back(b); }
uint32_t Machine::pc() { return m68k_get_reg(cur == this ? nullptr : cpu.data(), M68K_REG_PC); }

unsigned Machine::fetch16(uint32_t a) {
	if (a >= 0xc00000 && a < 0xc40000) return be16(&os[a - 0xc00000]);
	if (a >= 0xff0000) return be16(&ram[a & 0xfffe]);
	if (a < 0x10000) {
		if (m68k_get_reg(nullptr, M68K_REG_SR) & 0x2000) return be16(&os[a]);
		return be16(&ram[a]);
	}
	return rd16(a);
}

unsigned Machine::rd16(uint32_t a) {
	if (a >= 0xff0000 || a < 0x10000) return be16(&ram[a & 0xfffe]);
	if (a >= 0xc00000 && a < 0xc40000) return be16(&os[a - 0xc00000]);
	if (a >= 0x330000 && a < 0x380000 && model != VFX) return be16(&seqram[a - 0x330000]);
	if (a >= 0x200000 && a < 0x200020) {
		const bool was = otis.irq(); const unsigned v = otis.read((a >> 1) & 15);
		if (was != otis.irq()) lines();
		return v;
	}
	return 0xff00 | rd8(a | 1);
}
unsigned Machine::rd8(uint32_t a) {
	if (a >= 0xff0000 || a < 0x10000) return ram[a & 0xffff];
	if (a >= 0xc00000 && a < 0xc40000) return os[a - 0xc00000];
	if (a >= 0x330000 && a < 0x380000 && model != VFX) return seqram[a - 0x330000];
	if (a >= 0x200000 && a < 0x200020) return (rd16(a & ~1u) >> (a & 1 ? 0 : 8)) & 0xff;
	if (a & 1) {
		if (a >= 0x280000 && a < 0x280020) return duart.read((a >> 1) & 15, cycleNow());
		if (a >= 0x260000 && a < 0x260200) return esp.hostRead((a >> 1) & 0xff);
		if (a >= 0x2e0000 && a < 0x300000) return 0xff;
	}
	unmapped++; lastUnmapped = a;
	return 0xff;
}
void Machine::wr16(uint32_t a, unsigned d) {
	if (a >= 0xff0000 || a < 0x10000) { ram[a & 0xfffe] = d >> 8; ram[(a & 0xfffe) + 1] = d; return; }
	if (a >= 0x330000 && a < 0x380000 && model != VFX) { seqram[a - 0x330000] = d >> 8; seqram[a - 0x32ffff] = d; return; }
	if (a >= 0x200000 && a < 0x200020) { otis.write((a >> 1) & 15, d, 0xffff); return; }
	wr8(a | 1, d & 0xff);
}
void Machine::wr8(uint32_t a, unsigned d) {
	if (a >= 0xff0000 || a < 0x10000) { ram[a & 0xffff] = d; return; }
	if (a >= 0x330000 && a < 0x380000 && model != VFX) { seqram[a - 0x330000] = d; return; }
	if (a >= 0x200000 && a < 0x200020) { otis.write((a >> 1) & 15, d | (d << 8), a & 1 ? 0xff : 0xff00); return; }
	if (a & 1) {
		if (a >= 0x280000 && a < 0x280020) { duart.write((a >> 1) & 15, d, cycleNow()); if (running) m68k_end_timeslice(); return; }
		if (a >= 0x260000 && a < 0x260200) { esp.hostWrite((a >> 1) & 0xff, d); return; }
		if (a >= 0x2e0000 && a < 0x300000) return;
	}
	unmapped++; lastUnmapped = a;
}

void Machine::tick(int32_t &l, int32_t &r) {
	sampleEnd += 16 * otis.voices();
	while (now < sampleEnd) {
		duart.advance(now);
		if (now >= panelAt && !panel.tx.empty() && duart.canReceive(1)) {
			duart.receive(1, panel.tx.front()); panel.tx.pop_front(); panelAt = now + int64_t(cpuHz * 11 / 62500);
		}
		if (now >= midiAt && !midiIn.empty() && duart.canReceive(0)) {
			duart.receive(0, midiIn.front()); midiIn.pop_front(); midiAt = now + int64_t(cpuHz * 10 / 31250);
		}
		lines();
		const int64_t slice = std::max<int64_t>(1, std::min(sampleEnd, duart.next()) - now);
		base = now; running = true;
		now += m68k_execute(int(slice));
		running = false;
	}
	int32_t ch[8];
	otis.tick(ch);
	for (int i = 0; i < 6; i++) esp.setSer(i, ch[i + 2]);
	if (!espHalted && useEsp) esp.run();
	l = esp.ser(6) + ch[0]; r = esp.ser(7) + ch[1];
}
