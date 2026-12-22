// license:BSD-3-Clause
// Favourites: 64 VFX programs of 530 bytes, named by their own 11 characters, in one file shared by every project and every instance.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unistd.h>

class Favourites {
public:
	static constexpr int SLOTS = 64, SIZE = 530, NAME = 498, LETTERS = 11;
	struct Slot { uint8_t used, data[SIZE]; };
	std::atomic<int> generation{ 0 };

	static Favourites &shared() { static Favourites f; return f; }
	void open(const std::string &path) {    // once; a missing or damaged file is an empty list
		std::lock_guard<std::mutex> g(mu_); if (!path_.empty()) return;
		path_ = path; FILE *f = fopen(path.c_str(), "rb"); if (!f) return;
		char head[8]; static Slot s[SLOTS];
		if (fread(head, 1, 8, f) == 8 && !memcmp(head, HEAD, 8) && fread(s, sizeof(Slot), SLOTS, f) == SLOTS) memcpy(s_, s, sizeof s_);
		fclose(f); generation++;
	}
	bool get(int i, uint8_t *data) { std::lock_guard<std::mutex> g(mu_); if (i < 0 || i >= SLOTS || !s_[i].used) return false; memcpy(data, s_[i].data, SIZE); return true; }
	std::string name(int i) { std::lock_guard<std::mutex> g(mu_); return i < 0 || i >= SLOTS || !s_[i].used ? "" : trimmed(s_[i].data + NAME); }
	int free() { std::lock_guard<std::mutex> g(mu_); for (int i = 0; i < SLOTS; i++) if (!s_[i].used) return i; return -1; }
	bool put(int i, const uint8_t *data) {    // nullptr clears the slot; false: the file could not be written, nothing changed
		std::lock_guard<std::mutex> g(mu_); if (i < 0 || i >= SLOTS) return false;
		const Slot old = s_[i]; if (data) { s_[i].used = 1; memcpy(s_[i].data, data, SIZE); } else memset(&s_[i], 0, sizeof(Slot));
		if (!write()) { s_[i] = old; return false; }
		generation++; return true;
	}
	static std::string trimmed(const uint8_t *p) { std::string s((const char *)p, LETTERS); const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' '); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }

private:
	static constexpr const char *HEAD = "VFXFAV1\n";
	std::mutex mu_; std::string path_; Slot s_[SLOTS] = {};
	bool write() {    // beside the old file, then in its place: a power cut leaves one or the other
		const std::string t = path_ + ".tmp"; FILE *f = fopen(t.c_str(), "wb"); if (!f) return false;
		bool ok = fwrite(HEAD, 1, 8, f) == 8 && fwrite(s_, sizeof(Slot), SLOTS, f) == SLOTS; ok = !fflush(f) && !fsync(fileno(f)) && ok; ok = !fclose(f) && ok;
		if (ok) ok = !rename(t.c_str(), path_.c_str());
		if (!ok) remove(t.c_str());
		return ok;
	}
};
