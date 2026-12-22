// license:BSD-3-Clause
// The machine at the host's sample rate: 29762 Hz -> host with a windowed-sinc polyphase filter.
#pragma once
#include "machine.h"
#include <cmath>

class Engine {
public:
	Machine m;
	void setRate(double hz) { host = hz; build(); }
	void reset() { m.reset(); memset(hl, 0, sizeof hl); memset(hr, 0, sizeof hr); pos = 0; w = 0; }
	void clearTail() { memset(hl, 0, sizeof hl); memset(hr, 0, sizeof hr); }
	void render(float *l, float *r, int n) {
		m.enter();
		const double step = m.sampleRate() / host;
		for (int i = 0; i < n; i++) {
			pos += step;
			while (pos >= 1) { pos -= 1; int32_t a, b; m.tick(a, b); w = (w + 1) % TAPS; hl[w] = hl[w + TAPS] = a * (1 / 32768.f); hr[w] = hr[w + TAPS] = b * (1 / 32768.f); }
			const double ph = pos * PHASES; const int p = int(ph); const float f = float(ph - p);
			const float *k0 = tab[p], *k1 = tab[p + 1], *xl = hl + w + 1, *xr = hr + w + 1;    // oldest first
			float sl = 0, sr = 0;
			for (int t = 0; t < TAPS; t++) { const float k = k0[t] + f * (k1[t] - k0[t]); sl += xl[t] * k; sr += xr[t] * k; }
			l[i] = sl; r[i] = sr;
		}
		m.leave();
	}
private:
	static constexpr int TAPS = 32, PHASES = 128;
	float tab[PHASES + 1][TAPS], hl[2 * TAPS] = { 0 }, hr[2 * TAPS] = { 0 };
	double host = 44100, pos = 0; int w = 0;
	void build() {
		const double PI = 3.14159265358979323846, cut = 0.93 * std::min(1.0, host / 29761.9);
		const auto bessel = [](double x) { double s = 1, t = 1; for (int k = 1; k < 30; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
		for (int p = 0; p <= PHASES; p++) {
			double sum = 0;
			for (int t = 0; t < TAPS; t++) {
				const double x = t - (TAPS / 2 - 1) - double(p) / PHASES, u = x / (TAPS / 2);
				const double win = std::abs(u) >= 1 ? 0 : bessel(8 * std::sqrt(1 - u * u)) / bessel(8);
				sum += tab[p][t] = float((x == 0 ? cut : std::sin(PI * cut * x) / (PI * x)) * win);
			}
			for (int t = 0; t < TAPS; t++) tab[p][t] /= float(sum);
		}
	}
};
