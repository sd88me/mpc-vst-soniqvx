#pragma once
#include <cstdint>
// Fixed-size byte queue: no allocation on the audio thread, plain data for snapshots. Full: the new byte is dropped.
template<uint16_t N> struct Fifo {
	static_assert((N & (N - 1)) == 0, "power of two");
	uint8_t b[N] = {}; uint16_t r = 0, w = 0;
	bool empty() const { return r == w; }
	int size() const { return uint16_t(w - r); }
	void push(uint8_t v) { if (size() < N) b[w++ & (N - 1)] = v; }
	uint8_t pop() { return b[r++ & (N - 1)]; }
	void clear() { r = w = 0; }
};
