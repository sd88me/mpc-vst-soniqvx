// Sine sweep points through the resampler's own filter table: level and worst alias/noise.
#define private public
#include "../src/engine/engine.h"
#undef private
#include <cstdio>
int main() {
	for (double host : { 44100., 48000. }) for (double hz : { 100., 1000., 5000., 10000., 12000. }) {
		static Engine e; e.setRate(host); const double sr = 29761.9; double pos = 0; long k = 0; const int T = Engine::TAPS; std::vector<double> x;
		for (int i = 0; i < 20000; i++) {
			pos += sr / host; while (pos >= 1) { pos -= 1; e.w = (e.w + 1) % T; e.hl[e.w] = e.hl[e.w + T] = float(std::sin(2 * M_PI * hz * k++ / sr)); }
			const double ph = pos * Engine::PHASES; const int p = int(ph); const float f = ph - p; double s = 0;
			for (int t = 0; t < T; t++) s += e.hl[e.w + 1 + t] * (e.tab[p][t] + f * (e.tab[p + 1][t] - e.tab[p][t]));
			if (i > 1000) x.push_back(s);
		}
		double c = 0, d = 0, cc = 0, dd = 0, cd = 0; const double w = 2 * M_PI * hz / host;
		for (size_t i = 0; i < x.size(); i++) { const double a = std::cos(w * i), b = std::sin(w * i); c += x[i] * a; d += x[i] * b; cc += a * a; dd += b * b; cd += a * b; }
		const double det = cc * dd - cd * cd, A = (c * dd - d * cd) / det, B = (d * cc - c * cd) / det; double res = 0;
		for (size_t i = 0; i < x.size(); i++) { const double q = x[i] - A * std::cos(w * i) - B * std::sin(w * i); res += q * q; }
		printf("%5.0f Hz host, %5.0f Hz tone: level %+.2f dB, residue %.0f dB\n", host, hz, 20 * std::log10(std::hypot(A, B)), 10 * std::log10(res / x.size() * 2 + 1e-20));
	}
}
