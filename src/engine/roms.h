// license:BSD-3-Clause
// Finds the user's ROM dumps in a folder by size and CRC-32, whatever their names.
#pragma once
#include <cstdint>
#include <cstdio>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <vector>

struct Roms {
	enum Id { VFX_LO, VFX_HI, SD_LO, SD_HI, U14, U15, U16, U37, U38, COUNT };
	std::vector<uint8_t> f[COUNT];
	static uint32_t crc(const uint8_t *p, size_t n, uint32_t c = 0) {
		static const auto T = [] { std::vector<uint32_t> t(256); for (uint32_t i = 0; i < 256; i++) { uint32_t x = i; for (int k = 0; k < 8; k++) x = x >> 1 ^ (x & 1 ? 0xedb88320u : 0); t[i] = x; } return t; }();
		c = ~c; while (n--) c = c >> 8 ^ T[(c ^ *p++) & 255]; return ~c;
	}
	void scan(const std::string &dir) {
		static const struct { Id id; uint32_t size, crc; } KNOWN[] = { { VFX_LO, 0x10000, 0x6a93f5b4 }, { VFX_HI, 0x10000, 0x86994661 }, { SD_LO, 0x20000, 0xfaa613a6 }, { SD_HI, 0x10000, 0x618c0aa8 }, { U14, 0x80000, 0x85592299 }, { U15, 0x80000, 0xa7deec02 }, { U16, 0x80000, 0xc3ddaf95 }, { U37, 0x100000, 0xd706cef3 }, { U38, 0x100000, 0xa904190e } };
		DIR *d = opendir(dir.c_str()); if (!d) return;
		while (dirent *e = readdir(d)) {
			const std::string p = dir + "/" + e->d_name; struct stat st;
			if (stat(p.c_str(), &st) || !S_ISREG(st.st_mode)) continue;
			bool want = false; for (auto &k : KNOWN) want |= k.size == uint64_t(st.st_size) && f[k.id].empty();
			if (!want) continue;
			std::vector<uint8_t> v(st.st_size); FILE *h = fopen(p.c_str(), "rb"); if (!h) continue;
			const bool ok = fread(v.data(), 1, v.size(), h) == v.size(); fclose(h); if (!ok) continue;
			uint32_t c = crc(v.data(), v.size());
			if (v.size() == 0x80000 && c == 0xc0055975) { v.erase(v.begin()); v.push_back(0xff); c = crc(v.data(), v.size()); }    // the old u15 dump: one byte late
			for (auto &k : KNOWN) if (k.size == v.size() && k.crc == c) f[k.id] = v;
		}
		closedir(d);
	}
	static const char *name(int i) { static const char *N[] = { "VFX OS 2.30 LOW", "VFX OS 2.30 HIGH", "SD-1 OS LOW", "SD-1 OS HIGH", "U14", "U15", "U16", "U37", "U38" }; return N[i]; }
};
