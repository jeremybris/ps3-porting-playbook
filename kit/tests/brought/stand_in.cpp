// Stands in for RPCS3 (also for its --decrypt: a made-up licence is the content's sum of bytes, 16 times) in brought_test.py: installs the package that a made-up disc brings, as RPCS3 does for one that is not encrypted with a key (a debug package). FAKE_NOTE: a file that gets a line for each start
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
namespace fs = std::filesystem; static const wchar_t* const kWord = L"RPCS3_CONFIG_DIR";
static std::string get(const fs::path& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
static uint64_t be(const std::string& b, size_t at, int n) { uint64_t v = 0; for (int i = 0; i < n; i++) v = v << 8 | (uint8_t)b[at + i]; return v; }
static std::string app_version(const std::string& sfo) { size_t i = sfo.find("01.", 20); return i == sfo.npos ? "" : sfo.substr(i, 5); }
int wmain(int n, wchar_t** a) {
    if (const wchar_t* w = _wgetenv(L"FAKE_NOTE")) { std::ofstream(w, std::ios::app) << "start\n"; } const wchar_t* own = _wgetenv(kWord); if (n < 3 || wcscmp(a[1], L"--headless") || !own) return 1;
    if (!wcscmp(a[2], L"--decrypt") && getenv("FAKE_OLD")) return 0;
    if (!wcscmp(a[2], L"--decrypt") && getenv("FAKE_CRASH")) return 5;
    if (!wcscmp(a[2], L"--decrypt")) {                                 // as the real one: NAME.unedat beside each file, the first failure ends it, and it says 0 all the same
        for (int i = 3; i < n; i += 2) { const fs::path p = a[i]; const std::string d = get(p), id = d.substr(16, 48).c_str(), key = get(fs::path(own) / "dev_hdd0/home/00000001/exdata" / (id + ".rap")); char sum = 0; for (char c : id) sum += c; if (d.size() < 0x90 || key != std::string(16, sum)) { printf("no licence for %s\n", id.c_str()); return 0; } fs::path to = p; to += ".unedat"; std::ofstream(to, std::ios::binary) << (getenv("FAKE_HALF") ? "pla" : "plain " + d.substr(0x90)); }
        return 0;
    }
    const std::string b = get(fs::path(a[2]).parent_path().parent_path() / "PKGDIR/PKG00/INSTALL.PKG"); if (b.size() < 0x100) return 1; const size_t from = (size_t)be(b, 0x20, 8); std::string dir, version; std::string needs; bool patch = false; for (size_t i = 0, x = (size_t)be(b, 8, 4); i < be(b, 12, 4); i++) { const size_t what = be(b, x, 4), len = be(b, x + 4, 4); if (what == 3) patch = be(b, x + 8, 4) & 0x10; if (what == 10) dir = b.c_str() + x + 16; if (what == 11) { char t[8]; snprintf(t, 8, "%02x.%02x", (unsigned)be(b, x + 8, 1), (unsigned)be(b, x + 9, 1)); needs = t; } x += 8 + len; }
    auto plain = [&](size_t at, size_t size) { std::string r = b.substr(from + at, size); for (size_t i = 0; i < r.size(); i += 16) { uint8_t in[64] = {}, out[20]; memcpy(in, &b[0x60], 8); memcpy(in + 8, &b[0x60], 8); memcpy(in + 16, &b[0x68], 8); memcpy(in + 24, &b[0x68], 8); uint64_t k = (at + i) / 16; for (int j = 0; j < 8; j++) in[63 - j] = (uint8_t)(k >> 8 * j); BCryptHash(BCRYPT_SHA1_ALG_HANDLE, nullptr, 0, in, 64, out, 20); for (size_t j = 0; j < 16 && i + j < r.size(); j++) r[i + j] ^= (char)out[j]; } return r; };
    const fs::path to = fs::path(own) / "dev_hdd0/game" / dir; if (getenv("FAKE_NEEDS") && !needs.empty() && app_version(get(to / "PARAM.SFO")) != needs) { printf("install failed: another version is needed\n"); return 1; } const size_t many = (size_t)be(b, 0x14, 4); const std::string list = plain(0, many * 32);
    for (int turn = 0; turn < 2; turn++) for (size_t i = 0; i < many; i++) { const size_t q = i * 32; const std::string name = plain(be(list, q, 4), be(list, q + 4, 4)), data = plain((size_t)be(list, q + 8, 8), (size_t)be(list, q + 16, 8));
        if (!turn) { if (name == "PARAM.SFO" && patch && app_version(get(to / name)) > app_version(data)) { printf("install failed: a newer one is there\n"); return 1; } continue; } if ((be(list, q + 24, 4) & 255) == 4) fs::create_directories(to / name); else { fs::create_directories((to / name).parent_path()); std::ofstream(to / name, std::ios::binary) << data; } }
    printf("installed %s\n", dir.c_str()); return 0;
}
