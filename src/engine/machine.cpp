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
void Machine::leave() { m68k_set_context(nullptr); cur = nullptr; }

bool Machine::load(Model m, const std::string &d, std::string &err) {
	model = m;
	const bool sd = m == SD1_32;
	Roms roms; roms.scan(d);
	std::vector<int> need = { sd ? Roms::SD_LO : Roms::VFX_LO, sd ? Roms::SD_HI : Roms::VFX_HI, Roms::U14, Roms::U15, Roms::U16 };
	if (sd) { need.push_back(Roms::U37); need.push_back(Roms::U38); }
	err.clear();
	for (int i : need) if (roms.f[i].empty()) err += (err.empty() ? "" : ", ") + std::string(Roms::name(i));
	if (!err.empty()) return false;
	const auto &lo = roms.f[need[0]], &hi = roms.f[need[1]], &a = roms.f[Roms::U14], &b = roms.f[Roms::U15], &n = roms.f[Roms::U16];
	os.assign(0x40000, 0xff);
	for (size_t i = 0; i < lo.size(); i++) os[i * 2 + 1] = lo[i];
	for (size_t i = 0; i < hi.size(); i++) os[i * 2] = hi[i];
	osCrc = Roms::crc(os.data(), os.size());
	for (int i = 0; i < 0x80000; i++) {    // 12-bit samples: 8 bits + a nibble of u16, u14's in the high half of the byte
		wave0[i] = int16_t((a[i] << 8) | (n[i] & 0xf0));
		wave0[i + 0x80000] = int16_t((b[i] << 8) | ((n[i] & 0x0f) << 4));
	}
	if (sd) for (int i = 0; i < 0x80000; i++) {
		const auto &x = roms.f[Roms::U38], &y = roms.f[Roms::U37];
		wave1[i] = int16_t(x[2 * i] | (x[2 * i + 1] << 8));
		wave1[i + 0x80000] = int16_t(y[2 * i] | (y[2 * i + 1] << 8));
	}
	cpuHz = sd ? 30.47618e6 / 2 : 10e6;
	duart.cpuHz = cpuHz; duart.clockHz = sd ? 4e6 : 5e6;
	return true;
}

void Machine::cpuReset() {
	std::fill(cpu.begin(), cpu.end(), 0);
	enter();
	cpuInit(); m68k_set_cpu_type(M68K_CPU_TYPE_68000);
	m68k_set_irq(0);
	m68k_pulse_reset();
	leave();
}
void Machine::reset() {
	otis.reset(); esp.reset(); panel.reset(); duart.reset(); midiIn.clear();
	duart.setIp(1, true);    // no cartridge
	espHalted = true; now = base = sampleEnd = panelAt = midiAt = 0;
	cpuReset();
}

// ---- snapshot: "SDX1", firmware CRC, plain CPU size, body CRC, body length, body (runs of zeros packed) ----
extern "C" unsigned sd1_cpu_plain_size(void);
template<class A> void Machine::visit(A &a) {
	a.raw(cpu.data(), sd1_cpu_plain_size()); a.raw(ram.data(), ram.size());
	if (model != VFX) a.raw(seqram.data(), seqram.size());
	a(otis.s); a(duart.s); esp.visit(a); panel.visit(a); a(analog); a(midiIn);
	a(now); a(base); a(sampleEnd); a(panelAt); a(midiAt); a(espHalted); a(duartLine); a(outPort);
}
namespace {
struct Writer { std::vector<uint8_t> v; void raw(const void *p, size_t n) { v.insert(v.end(), (const uint8_t *)p, (const uint8_t *)p + n); } template<class T> void operator()(T &t) { raw(&t, sizeof t); } };
struct Reader { const uint8_t *p; void raw(void *d, size_t n) { memcpy(d, p, n); p += n; } template<class T> void operator()(T &t) { raw(&t, sizeof t); } };
void put32(std::vector<uint8_t> &o, uint32_t v) { for (int i = 0; i < 4; i++) o.push_back(v >> (8 * i)); }
uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
}
void Machine::save(std::vector<uint8_t> &out) {
	Writer w; visit(w);
	out.assign({ 'S', 'D', 'X', '1' });
	put32(out, osCrc); put32(out, sd1_cpu_plain_size()); put32(out, Roms::crc(w.v.data(), w.v.size())); put32(out, w.v.size());
	for (size_t i = 0; i < w.v.size();) {    // a zero byte is followed by the run length - 1
		if (w.v[i]) { out.push_back(w.v[i++]); continue; }
		size_t n = 1; while (n < 256 && i + n < w.v.size() && !w.v[i + n]) n++;
		out.push_back(0); out.push_back(n - 1); i += n;
	}
}
bool Machine::restore(const uint8_t *p, size_t n) {
	if (n < 20 || memcmp(p, "SDX1", 4) || get32(p + 4) != osCrc || get32(p + 8) != sd1_cpu_plain_size()) return false;
	Writer size; visit(size);
	std::vector<uint8_t> v; v.reserve(size.v.size());
	for (size_t i = 20; i < n && v.size() <= size.v.size(); i++) { if (p[i]) v.push_back(p[i]); else if (++i < n) v.insert(v.end(), p[i] + 1, 0); }
	if (v.size() != size.v.size() || get32(p + 16) != v.size() || get32(p + 12) != Roms::crc(v.data(), v.size())) return false;
	cpuReset();
	Reader r{ v.data() }; visit(r);
	esp.restored(); panel.restored(); otis.s.active &= 0x1f;
	return true;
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
void Machine::duartTx(int ch, uint8_t b) { if (ch) panel.receive(b); else if (midiOut) midiOut->push_back(b); }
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
			duart.receive(1, panel.tx.pop()); panelAt = now + int64_t(cpuHz * 11 / 62500);
		}
		if (now >= midiAt && !midiIn.empty() && duart.canReceive(0)) {
			duart.receive(0, midiIn.pop()); midiAt = now + int64_t(cpuHz * 10 / 31250);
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
