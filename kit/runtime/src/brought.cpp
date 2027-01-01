// What lies outside the port's own folders, looked at once before the game begins:
//   TMX_SAVES=FOLDER     where the player's saved games and trophies go (the user of the console, /dev_hdd0/home/00000001). PROGRAM.exe names a folder in Windows' "Saved Games". Without it they lie in user/, as in every test
//   TMX_CONTENT=FOLDER   "updates or DLC": packages (.pkg) and folders that the player puts there become part of the game at the next start. Without it nothing is looked for
//   TMX_RPCS3=rpcs3.exe  who unpacks the packages and unlocks DLC with the player's licences (.rap): this port has no keys
// What is brought in is copied to user/dev_hdd0/game/..., where a console installs it. The player's files are only read.
#include "rt.h"
#include "brought.h"
#include "game_file.h"
#include "game.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <set>
#include <thread>
#ifdef _WIN32
#include <bcrypt.h>
#include <commdlg.h>
#include <shlobj.h>
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#endif
namespace fs = std::filesystem;
namespace tmx::rt {
static std::string utf8(const fs::path& p) { auto s = p.generic_u8string(); return std::string(s.begin(), s.end()); }
static fs::path from_utf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static fs::path given(const wchar_t* name) { wchar_t w[2000]; const DWORD n = GetEnvironmentVariableW(name, w, 2000); return n && n < 2000 ? fs::path(std::wstring(w, n)) : fs::path(); }      // wide: the name of a user may have letters that the PC's old letter set lacks
static std::string file_name(const fs::path& p) { return utf8(p.filename()); }
static bool is_file(const fs::path& p) { std::error_code e; return fs::is_regular_file(p, e); }
static bool is_dir(const fs::path& p) { std::error_code e; return fs::is_directory(p, e); }
static std::string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
static bool spill(const fs::path& p, const std::string& s) { std::error_code e; fs::create_directories(p.parent_path(), e); std::ofstream f(p, std::ios::binary); f << s; f.close(); return !f.fail(); }
static bool same_name(const std::string& a, const std::string& b) { return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return tolower((unsigned char)x) == tolower((unsigned char)y); }); }
static bool starts(const std::string& s, const std::string& with) { return s.size() >= with.size() && same_name(s.substr(0, with.size()), with); }
static bool quiet() { for (const char* n : { "TMX_NO_BOX", "TMX_HIDDEN_WINDOW", "TMX_SECONDS", "TMX_NULL_GPU" }) if (const char* v = getenv(n); v && *v && strcmp(v, "0")) return true; return false; }      // a test, or nobody is there to read it

static void tell(const std::string&);
static bool rename_it(const fs::path& a, const fs::path& b) { for (int i = 0; i < 50; i++) { std::error_code e; fs::rename(a, b, e); if (!e) return true; if (!fs::exists(a, e)) return false; std::this_thread::sleep_for(std::chrono::milliseconds(20)); } return false; }      // a virus scanner may still look at a new file for a moment
static bool remove_it(const fs::path& p) { for (int i = 0; i < 50; i++) { std::error_code e; fs::remove_all(p, e); if (!e && !fs::exists(p, e)) return true; std::this_thread::sleep_for(std::chrono::milliseconds(20)); } return false; }
struct OneAtATime {                                                   // a second start while the first one still copies waits for it
#ifdef _WIN32
    HANDLE h; OneAtATime() { std::error_code e; std::wstring w = fs::absolute(from_utf8(paths.user), e).lexically_normal().wstring(); u64 n = 0xCBF29CE484222325; for (wchar_t c : w) n = (n ^ (u64)towlower(c)) * 0x100000001B3; h = CreateMutexW(nullptr, FALSE, (L"Local\\tmx_brought_" + std::to_wstring(n)).c_str()); if (h) WaitForSingleObject(h, INFINITE); }
    ~OneAtATime() { if (h) ReleaseMutex(h), CloseHandle(h); }
#endif
};

// ---- the saved games. A name with a ~ is never shown to the game (saves.cpp): NAME~keptN is one that made room, NAME~old and NAME~new are there while one is written
static void same_age(const fs::path& from, const fs::path& to) {       // the date of a saved game is that of its folder (saves.cpp): the list, the newest one and what the player reads go by it
#ifdef _WIN32
    auto open = [](const fs::path& p, DWORD how) { return CreateFileW(p.c_str(), how, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); }; FILETIME made, used, written; const HANDLE a = open(from, FILE_READ_ATTRIBUTES), b = open(to, FILE_WRITE_ATTRIBUTES);
    if (a != INVALID_HANDLE_VALUE && b != INVALID_HANDLE_VALUE && GetFileTime(a, &made, &used, &written)) SetFileTime(b, &made, nullptr, &written); for (HANDLE h : { a, b }) if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
#else
    std::error_code e; if (const auto t = fs::last_write_time(from, e); !e) fs::last_write_time(to, t, e);
#endif
}
static std::string copy_whole(const fs::path& from, const fs::path& to) {      // under another name until all of it is there; empty = done
    std::error_code e; fs::path half = to; half += "~half"; if (!remove_it(half)) return utf8(half) + " is in the way"; fs::create_directories(to.parent_path(), e); if (!e) fs::copy(from, half, fs::copy_options::recursive, e); if (!e) same_age(from, half); if (!e && !rename_it(half, to)) e = std::make_error_code(std::errc::permission_denied); if (!e) return {}; const std::string why = e.message(); remove_it(half); return why;
}
static std::map<std::string, fs::path> files_of(const fs::path& d) { std::map<std::string, fs::path> m; std::error_code e; for (auto i = fs::recursive_directory_iterator(d, e); !e && i != fs::recursive_directory_iterator(); i.increment(e)) if (is_file(i->path())) m[utf8(i->path().lexically_relative(d))] = i->path(); return m; }
static bool same_files(const fs::path& a, const fs::path& b) { auto x = files_of(a), y = files_of(b); if (x.size() != y.size()) return false; for (auto& [n, p] : x) if (!y.count(n) || slurp(p) != slurp(y[n])) return false; return true; }
static fs::file_time_type newest(const fs::path& d) { auto t = fs::file_time_type::min(); for (auto& [n, p] : files_of(d)) { std::error_code e; if (const auto x = fs::last_write_time(p, e); !e) t = std::max(t, x); } return t; }
static fs::path spare(const fs::path& d) { for (int i = 1;; i++) { fs::path p = d; p += "~kept" + std::to_string(i); std::error_code e; if (!fs::exists(p, e)) return p; } }
static fs::path with(const fs::path& p, const char* tail) { fs::path x = p; x += tail; return x; }
// Trophies of the same set: those that are missing are added by trophies.cpp, which takes COMING.TXT in before the game asks
static std::string add_trophies(const fs::path& from, const fs::path& set) { const std::string more = slurp(from), was = slurp(set / "COMING.TXT"); if (more.empty() || slurp(set / "TROPHIES.TXT") == more || was.find(more) != was.npos) return {}; return spill(set / "COMING.TXT", was.empty() ? more : was + "\n" + more) ? "" : utf8(set) + " cannot be written"; }
// What an earlier version of the port has saved, or this one before there was the place, is copied there and stays where it is as well. If the same save is in both, the newer one counts and the other one is kept beside it. All or nothing: else the player would go on without some of them
static std::string copy_saves(const fs::path& old, const fs::path& to, u32& copied, u32& aside) {
    std::vector<fs::path> made; std::vector<std::pair<fs::path, fs::path>> moved; std::string wrong; std::error_code e; auto copy = [&](const fs::path& a, const fs::path& b) { if (wrong = copy_whole(a, b); wrong.empty()) made.push_back(b), copied++; else wrong = utf8(a) + ": " + wrong; };
    auto list = [](const fs::path& d) { std::vector<fs::path> v; std::error_code x; for (auto i = fs::directory_iterator(d, x); !x && i != fs::directory_iterator(); i.increment(x)) v.push_back(i->path()); std::sort(v.begin(), v.end()); return v; };
    for (auto& p : list(old / "savedata")) {
        const std::string n = utf8(p.filename()), name = n.substr(0, n.find('~')), tail = n.substr(name.size()); if (!wrong.empty()) break; fs::path from = p; const fs::path here = old / "savedata" / name, there = to / "savedata" / name;
        if (tail.starts_with("~kept")) { bool is = false; for (auto& q : list(to / "savedata")) is |= starts(utf8(q.filename()), name + "~kept") && same_files(p, q); if (!is) copy(p, spare(there)); continue; }
        if (tail == "~old" && !fs::exists(here, e)) { if (is_dir(with(here, "~new"))) from = with(here, "~new"); } else if (!tail.empty()) continue;      // the program stopped while it wrote: as recover() in saves.cpp sees it. ~coming: pass_on
        if (!fs::exists(there, e)) { if (fs::exists(with(there, "~old"), e)) copy(from, spare(there)), aside++; else copy(from, there); continue; } if (same_files(from, there)) continue; aside++;
        if (newest(from) <= newest(there)) { copy(from, spare(there)); continue; } const fs::path away = spare(there); if (!rename_it(there, away)) { wrong = utf8(there) + " is in use"; break; } moved.push_back({ there, away }); copy(from, there);
    }
    for (auto& p : list(old / "trophy")) if (wrong.empty()) { const fs::path there = to / "trophy" / p.filename(); if (!fs::exists(there, e)) copy(p, there); else if (is_dir(p)) wrong = add_trophies(p / "TROPHIES.TXT", there); }
    if (!wrong.empty()) { for (auto& p : made) remove_it(p); for (auto i = moved.rbegin(); i != moved.rend(); ++i) rename_it(i->second, i->first); } return wrong;
}
// What the setup has brought over from the player's RPCS3 lies ready in the user folder (launcher/src/bring_saves.h: NAME~coming, trophy/SET/COMING.TXT), at any time: it goes on to where the game looks for it, once
static void pass_on(const fs::path& old, const fs::path& to) {
    std::vector<fs::path> v, sets; std::error_code e, x; for (auto i = fs::directory_iterator(old / "savedata", e); !e && i != fs::directory_iterator(); i.increment(e)) { const std::string n = utf8(i->path().filename()); if (n.ends_with("~passed")) remove_it(i->path()); else if (n.size() > 7 && n.ends_with("~coming")) v.push_back(i->path()); } for (auto i = fs::directory_iterator(old / "trophy", x); !x && i != fs::directory_iterator(); i.increment(x)) if (is_file(i->path() / "COMING.TXT")) sets.push_back(i->path());
    for (auto& p : v) { fs::path gone = p; gone.replace_filename(from_utf8(utf8(p.filename()) + "~passed")); const fs::path there = to / "savedata" / p.filename(); std::string wrong = remove_it(there) ? copy_whole(p, there) : "it is in use"; if (wrong.empty() && !rename_it(p, gone)) remove_it(there), wrong = "it is in use"; if (wrong.empty()) remove_it(gone), log("saved games: %s was brought over", utf8(there).c_str()); else log("saved games: %s cannot be brought over yet: %s", utf8(p).c_str(), wrong.c_str()); }      // another name first: half of a folder must not be passed on at the next start
    for (auto& p : sets) { const std::string wrong = add_trophies(p / "COMING.TXT", to / "trophy" / p.filename()); if (wrong.empty()) remove_it(p / "COMING.TXT"); else log("trophies: %s", wrong.c_str()); }
}
void saves_place() {
    paths.saves.clear(); const fs::path to = given(L"TMX_SAVES"); if (to.empty()) return; OneAtATime one;
    const fs::path old = from_utf8(paths.user) / "dev_hdd0/home/00000001", note = old / "MOVED.TXT"; std::error_code e; std::string places = slurp(note); fs::create_directories(to, e);
    if (!is_dir(to)) {
        log("saved games: %s cannot be used: %s", utf8(to).c_str(), e.message().c_str()); if (places.empty()) { log("saved games: they stay in %s", utf8(old).c_str()); return; }
        tell("Your saved games are in this folder, and it cannot be reached now:\n\n" + utf8(to) + "\n\nIs its drive connected? The game is not started, so that you do not go on from an old saved game. Nothing is lost."); fflush(stdout); fflush(stderr); TerminateProcess(GetCurrentProcess(), quiet() ? 1u : 0u); }      // it was used already: to go on in the old place would show the saves of long ago
    const std::string who = " (" + utf8(given(L"USERNAME")) + ", " + utf8(given(L"COMPUTERNAME")) + ")\r\n", line = "> " + utf8(to) + who; auto low = [](std::string x) { for (char& c : x) c = (char)tolower((unsigned char)c); return x; };
    if (("\n" + low(places)).find("\n" + low(line)) == std::string::npos) {      // the first start with this place. Another user of this PC, or another PC, has another one
        // The same user on the same PC has another place now ("Saved Games" was moved in Windows): the saves of long ago are not the ones to go on with, but those of the place before
        auto holds = [](const fs::path& d) { std::error_code x; for (const char* k : { "savedata", "trophy" }) if (is_dir(d / k) && !fs::is_empty(d / k, x)) return true; return false; }; fs::path from = old; std::string lost; auto when = fs::file_time_type::min();
        for (size_t i = 0, n; i < places.size(); i = n + 2) { n = std::min(places.find("\r\n", i), places.size()); const std::string l = places.substr(i, n - i) + "\r\n"; if (!l.starts_with("> ") || l.size() <= who.size() + 2 || !low(l).ends_with(low(who))) continue; const fs::path p = from_utf8(l.substr(2, l.size() - 2 - who.size())); if (!is_dir(p)) { lost = utf8(p); continue; } if (const auto t = newest(p); holds(p) && (from == old || t > when)) from = p, when = t; }
        const bool there = !places.empty() && holds(to); if (!there && from == old && !lost.empty()) tell("Your saved games were in this folder, and it cannot be reached now:\n\n" + lost + "\n\nThey are in another folder from now on, and the game begins with an older state of them. The newer ones are still in the folder above."), log("saved games: the place before cannot be reached: %s", lost.c_str());
        u32 copied = 0, aside = 0; std::string wrong = there ? "" : copy_saves(from, to, copied, aside); if (places.empty()) places = "The saved games are in another folder since then. What lies here is how they were before, and the game does not read it any more. The folder of each user who has played:\r\n";
        if (wrong.empty() && !spill(note, places + line)) wrong = utf8(note) + " cannot be written"; if (!wrong.empty()) { log("saved games: they could not be copied (%s) and stay in %s; the next start tries it again", wrong.c_str(), utf8(from).c_str()); if (from == old) return; tell("Your saved games could not be copied to their new folder:\n\n" + wrong + "\n\nThe game is not started. Nothing is lost, and the next start tries it again."); fflush(stdout); fflush(stderr); TerminateProcess(GetCurrentProcess(), quiet() ? 1u : 0u); }
        log("saved games: %u copied from %s, %u were there in another state: the newer one is used, the other one is kept as NAME~kept", copied, utf8(from).c_str(), aside);
    }
    paths.saves = utf8(to); while (!paths.saves.empty() && paths.saves.back() == '/') paths.saves.pop_back(); pass_on(old, to); log("saved games: %s", paths.saves.c_str());
}

// ---- packages: their open head says whose they are and what they bring
static u64 big(const std::string& b, size_t at, int n) { u64 v = 0; for (int i = 0; i < n; i++) v = v << 8 | (u8)b[at + (size_t)i]; return v; }
static bool good_folder(const std::string& s) { return !s.empty() && s.size() <= 32 && s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == s.npos; }      // what a console allows, and nothing that leads elsewhere
bool read_package(const fs::path& p, BroughtPackage& k) {
    std::error_code e; const u64 size = fs::file_size(p, e); if (e || size < 0x100) return false; std::ifstream f(p, std::ios::binary); std::string b((size_t)std::min<u64>(size, 0x4000), 0), end(32, 0); f.read(b.data(), (std::streamsize)b.size()); f.seekg(-32, std::ios::end); f.read(end.data(), 32); if (!f || memcmp(b.data(), "\x7FPKG", 4) || big(b, 6, 2) != 1) return false;      // 1: for the PlayStation 3
    k = {}; k.at = p; k.bytes = size; k.should = big(b, 0x18, 8); const std::string id(b.c_str() + 0x30, strnlen(b.c_str() + 0x30, 0x30)); if (id.size() < 16 || id[6] != '-') return false; k.title = id.substr(7, 9); k.content = id; for (int i = 0; i < 20; i++) { char t[4]; snprintf(t, sizeof t, "%02x", (u8)end[(size_t)i]); k.sum += t; }
    auto version = [&](size_t at) { char t[8]; snprintf(t, sizeof t, "%02x.%02x", (u8)b[at], (u8)b[at + 1]); return std::string(t); }; u64 x = big(b, 8, 4); const u64 many = big(b, 12, 4);
    for (u64 i = 0; i < many && i < 64 && x + 8 <= b.size(); i++) { const u64 what = big(b, x, 4), len = big(b, x + 4, 4); if (x + 8 + len > b.size()) break; if (what == 3 && len >= 4) k.patch = big(b, x + 8, 4) & 0x10; if (what == 10 && len > 8) { const std::string d = b.substr(x + 16, len - 8); k.folder = d.substr(0, d.find('\0')); } if (what == 8 && len >= 8) k.version = version(x + 14); if (what == 11 && len >= 2 && big(b, x + 8, 2)) k.needs = version(x + 8); x += 8 + len; }      // as RPCS3 reads them (unpkg.cpp). 3: what kind, 10 = a patch, and everything else is DLC; 8: the version it brings; 10: the folder it is installed in; 11: the version that has to be there
    if (!good_folder(k.folder)) k.folder = k.title; return true;
}
static std::map<std::string, std::string> texts_of(const fs::path& sfo) {      // the texts of a PARAM.SFO; empty = it is none
    std::map<std::string, std::string> t; const std::string b = slurp(sfo); auto n = [&](size_t at, int w) { u32 v = 0; if (at + (size_t)w <= b.size()) memcpy(&v, b.data() + at, (size_t)w); return v; }; if (b.size() < 20 || memcmp(b.data(), "\0PSF", 4)) return t; const u32 keys = n(8, 4), data = n(12, 4), many = std::min<u32>(n(16, 4), 256);
    for (u32 i = 0; i < many; i++) { const size_t q = 20 + i * 16, k = (size_t)keys + n(q, 2), v = (size_t)data + n(q + 12, 4), len = n(q + 4, 4); if (k >= b.size() || v > b.size() || len > b.size() - v || n(q + 2, 2) == 0x404) continue; const std::string x = b.substr(v, len); t[std::string(b.data() + k, strnlen(b.data() + k, b.size() - k))] = x.substr(0, x.find('\0')); } return t;
}
static std::string short_version(const std::string& v) { return v.size() == 5 && v[0] == '0' ? v.substr(1) : v; }

#ifdef _WIN32
// ---- a small window while the player waits: the game has none yet
struct Waiting {
    std::thread t; std::atomic<HWND> w{ nullptr }; std::atomic<bool> up{ false };
    explicit Waiting(const std::wstring& text) {
        if (quiet()) return; t = std::thread([this, text] {
            const int wide = 460, high = 110; HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_DLGMODALFRAME, L"STATIC", (L"\n" + text).c_str(), WS_POPUP | WS_BORDER | SS_CENTER, (GetSystemMetrics(SM_CXSCREEN) - wide) / 2, (GetSystemMetrics(SM_CYSCREEN) - high) / 2, wide, high, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
            if (h) SendMessageW(h, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), 0), ShowWindow(h, SW_SHOWNOACTIVATE); w = h; up = true; if (!h) return; MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { if (!m.hwnd && m.message == WM_APP) break; TranslateMessage(&m); DispatchMessageW(&m); } DestroyWindow(h); });
        while (!up) Sleep(1);
    }
    ~Waiting() { if (!t.joinable()) return; if (w) PostThreadMessageW(GetThreadId((HANDLE)t.native_handle()), WM_APP, 0, 0); t.join(); }
};
static void tell(const std::string& s) { if (!quiet()) MessageBoxW(nullptr, from_utf8(s).wstring().c_str(), from_utf8(game_file().title).wstring().c_str(), MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND); }

// ---- the player's RPCS3. It is only started, with a folder of ours for everything that it writes
static fs::path known(REFKNOWNFOLDERID id) { PWSTR w = nullptr; fs::path p; if (SHGetKnownFolderPath(id, 0, nullptr, &w) == S_OK) p = w; CoTaskMemFree(w); return p; }
static fs::path rpcs3(const fs::path& content, bool ask = true) {
    if (const fs::path p = given(L"TMX_RPCS3"); is_file(p)) return p; const fs::path note = from_utf8(paths.user) / "rpcs3.txt"; std::string s = slurp(note); while (!s.empty() && (u8)s.back() <= ' ') s.pop_back(); if (!s.empty() && is_file(from_utf8(s))) return from_utf8(s); if (is_file(content / "rpcs3.exe")) return content / "rpcs3.exe"; if (getenv("TMX_LOOK_ONLY_HERE")) return {};
    std::vector<fs::path> in = { known(FOLDERID_Desktop), known(FOLDERID_Documents), known(FOLDERID_Downloads), known(FOLDERID_ProgramFiles), known(FOLDERID_LocalAppData), known(FOLDERID_Profile) }; for (wchar_t d[] = L"A:\\"; d[0] <= L'Z'; d[0]++) if (GetLogicalDrives() >> (d[0] - L'A') & 1 && GetDriveTypeW(d) == DRIVE_FIXED) in.push_back(d);
    for (auto& p : in) if (!p.empty()) { for (const char* n : { "", "rpcs3", "Emulators/rpcs3", "Emulator/rpcs3", "Emulation/rpcs3", "Games/rpcs3" }) if (is_file(p / n / "rpcs3.exe")) return p / n / "rpcs3.exe"; std::error_code e; for (auto i = fs::directory_iterator(p, fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) if (starts(utf8(i->path().filename()), "rpcs3") && is_file(i->path() / "rpcs3.exe")) return i->path() / "rpcs3.exe"; }
    if (quiet() || !ask) return {}; tell("There are packages (.pkg) or licences (.rap) in the folder \"updates or DLC\". Your own RPCS3 unpacks the packages, and unlocks DLC with its licence.\n\nIt was not found by itself: please show where your rpcs3.exe is. Nothing in its folder is changed."); wchar_t f[2000] = L""; OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.lpstrFilter = L"RPCS3 (rpcs3.exe)\0rpcs3.exe\0"; o.lpstrFile = f; o.nMaxFile = 2000; o.lpstrTitle = L"Where is your rpcs3.exe?"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY; if (!GetOpenFileNameW(&o)) return {}; spill(note, utf8(f)); return f;
}
static std::string sum_of(const fs::path& p, u64 bytes) {             // SHA-1 of the first `bytes`
    std::string r; BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_HASH_HANDLE h = nullptr; if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA1_ALGORITHM, nullptr, 0) < 0) return r; if (BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0) >= 0) { std::ifstream f(p, std::ios::binary); std::vector<char> b(1 << 20); while (bytes && f) { f.read(b.data(), (std::streamsize)std::min<u64>(bytes, b.size())); const auto n = f.gcount(); if (n <= 0) break; BCryptHashData(h, (PUCHAR)b.data(), (ULONG)n, 0); bytes -= (u64)n; } UCHAR d[20]; if (!bytes && BCryptFinishHash(h, d, 20, 0) >= 0) for (UCHAR x : d) { char t[4]; snprintf(t, sizeof t, "%02x", x); r += t; } BCryptDestroyHash(h); } BCryptCloseAlgorithmProvider(a, 0); return r;
}
struct Ran { bool started = false, slow = false; DWORD code = 0; std::string said; };
static Ran run_unseen(const fs::path& exe, const std::wstring& words, const fs::path& in, const fs::path& own, const fs::path& grows, u32 patience) {      // on a desktop that is never shown, in a job that ends with us, without internet; slow: nothing new in `grows` for so many ms
    Ran r; std::error_code e; const std::wstring desk = L"tmx_brought_" + std::to_wstring(GetCurrentProcessId()); HDESK d = CreateDesktopW(desk.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr); HANDLE job = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l{}; l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &l, sizeof l);
    fs::create_directories(own / "temp", e); fs::create_directories(own / "log", e); const std::wstring temp = fs::path(own / "temp").make_preferred().wstring(); const std::vector<std::pair<std::wstring, std::wstring>> set = { { L"RPCS3_CONFIG_DIR", fs::path(own / "").make_preferred().wstring() }, { L"TEMP", temp }, { L"TMP", temp }, { L"http_proxy", L"http://127.0.0.1:9" }, { L"https_proxy", L"http://127.0.0.1:9" }, { L"all_proxy", L"http://127.0.0.1:9" } };
    std::wstring block; wchar_t* all = GetEnvironmentStringsW(); for (const wchar_t* x = all; *x; x += wcslen(x) + 1) if (std::none_of(set.begin(), set.end(), [&](auto& s) { return !_wcsnicmp(x, (s.first + L"=").c_str(), s.first.size() + 1); })) block += std::wstring(x) + L'\0'; FreeEnvironmentStringsW(all); for (auto& s : set) block += s.first + L"=" + s.second + L'\0'; block += L'\0';
    const fs::path out = own / "said.txt"; SECURITY_ATTRIBUTES sa{ sizeof sa, nullptr, TRUE }; HANDLE said = CreateFileW(out.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr); STARTUPINFOW s{}; s.cb = sizeof s; s.dwFlags = STARTF_USESTDHANDLES; s.hStdOutput = s.hStdError = said; std::wstring name = desk; if (d) s.lpDesktop = name.data(); PROCESS_INFORMATION p{}; std::wstring line = L"\"" + exe.wstring() + L"\" " + words;
    r.started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | BELOW_NORMAL_PRIORITY_CLASS, block.data(), in.c_str(), &s, &p); if (said != INVALID_HANDLE_VALUE) CloseHandle(said);
    if (r.started) { AssignProcessToJobObject(job, p.hProcess); ResumeThread(p.hThread); auto size = [&] { u64 n = 0; std::error_code x; for (auto i = fs::recursive_directory_iterator(grows, fs::directory_options::skip_permission_denied, x); !x && i != fs::recursive_directory_iterator(); i.increment(x)) { std::error_code y; if (i->is_regular_file(y)) if (const u64 k = fs::file_size(i->path(), y); !y) n += k; } return n; }; /* asked by its name: what the list of a folder says about an open file is old */ u64 was = 0; ULONGLONG last = GetTickCount64();
        while (WaitForSingleObject(p.hProcess, 300) == WAIT_TIMEOUT) { if (const u64 n = size(); n != was) was = n, last = GetTickCount64(); if (GetTickCount64() - last > patience) { r.slow = true; TerminateJobObject(job, 1); WaitForSingleObject(p.hProcess, 10000); break; } } GetExitCodeProcess(p.hProcess, &r.code); CloseHandle(p.hThread); CloseHandle(p.hProcess); }
    CloseHandle(job); if (d) CloseDesktop(d); r.said = slurp(out); if (r.said.size() > 900) r.said = "..." + r.said.substr(r.said.size() - 900); while (!r.said.empty() && (u8)r.said.back() <= ' ') r.said.pop_back(); return r;
}
static std::string made_up_sfo(int number) {                          // of a disc that brings nothing but one package. Sorted by name, as they have to be; "#1" is a number
    char id[16]; snprintf(id, sizeof id, "TMXP%05d", number); std::string keys, data, table; auto put = [](std::string& s, u32 x, int n) { s.append((const char*)&x, (size_t)n); }; const std::vector<std::pair<std::string, std::string>> v = { { "APP_VER", "01.00" }, { "ATTRIBUTE", "#0" }, { "BOOTABLE", "#1" }, { "CATEGORY", "DG" }, { "PARENTAL_LEVEL", "#1" }, { "PS3_SYSTEM_VER", "01.0000" }, { "RESOLUTION", "#63" }, { "SOUND_FORMAT", "#1" }, { "TITLE", "Packages" }, { "TITLE_ID", id }, { "VERSION", "01.00" } };
    for (auto& [k, x] : v) { const bool number_ = x[0] == '#'; std::string b; if (number_) put(b, (u32)atoi(x.c_str() + 1), 4); else b = x + '\0'; const u32 len = (u32)b.size(); b.resize((b.size() + 3) & ~size_t(3)); put(table, (u32)keys.size(), 2); put(table, number_ ? 0x404 : 0x204, 2); put(table, len, 4); put(table, (u32)b.size(), 4); put(table, (u32)data.size(), 4); keys += k + '\0'; data += b; }
    keys.resize((keys.size() + 3) & ~size_t(3)); std::string h("\0PSF", 4); put(h, 0x101, 4); put(h, (u32)(20 + table.size()), 4); put(h, (u32)(20 + table.size() + keys.size()), 4); put(h, (u32)v.size(), 4); return h + table + keys + data;
}
static fs::path ready(const fs::path& exe, const fs::path& own, std::string& wrong) {      // what is to be started, so that all it writes goes to `own`
    fs::path with = exe; std::error_code e; std::string b = slurp(exe); static const wchar_t word[] = L"RPCS3_CONFIG_DIR"; if (b.find(std::string((const char*)word, sizeof word)) == b.npos) {      // an older one would write into the player's own folder: a copy of it keeps everything beside itself
        for (auto i = fs::directory_iterator(exe.parent_path(), e); !e && i != fs::directory_iterator(); i.increment(e)) if (same_name(utf8(i->path().extension()), ".dll")) { std::error_code x; fs::copy_file(i->path(), own / i->path().filename(), fs::copy_options::overwrite_existing, x); } with = own / exe.filename(); std::error_code x; fs::copy_file(exe, with, fs::copy_options::overwrite_existing, x); if (x) wrong = "RPCS3 could not be copied: " + x.message(); if (is_dir(exe.parent_path() / "qt6")) fs::copy(exe.parent_path() / "qt6", own / "qt6", fs::copy_options::recursive | fs::copy_options::overwrite_existing, x); }
    return with;
}
// RPCS3's own way to install a package asks in a window. A disc may bring packages along (PS3_GAME/PKGDIR), and those it installs by itself before it starts the disc's program: so a disc is made up that has one package and no program (launcher/src/prepare.cpp does the same for the setup)
static std::string unpack(const fs::path& exe, const BroughtPackage& k, const fs::path& dir, const std::string& tree, int number) {      // into dir/tree/dev_hdd0/game; empty = done
    std::error_code e; const std::string name = utf8(k.at.filename()); const fs::path own = dir / tree, disc = dir / "disc/PS3_GAME", inside = disc / "PKGDIR/PKG00/INSTALL.PKG", game = own / "dev_hdd0/game"; if (k.bytes != k.should) return name + (k.bytes < k.should ? " is not complete" : " is longer than it should be") + ": get it again"; if (sum_of(k.at, k.bytes - 32) != k.sum) return name + " is damaged: it does not match its own checksum. Get it again";
    fs::create_directories(inside.parent_path(), e); fs::create_directories(disc / "USRDIR", e); fs::create_directories(own, e); fs::copy_file(k.at, inside, fs::copy_options::overwrite_existing, e); if (e) return name + " could not be copied: " + e.message(); SetFileAttributesW(inside.c_str(), FILE_ATTRIBUTE_NORMAL);
    if (!spill(disc / "PARAM.SFO", made_up_sfo(number)) || !spill(disc.parent_path() / "PS3_DISC.SFB", ".SFB" + std::string(0x5FC, '\0')) || !spill(disc / "USRDIR/EBOOT.BIN", "This is no program. RPCS3 installs what lies in PKGDIR and then finds nothing to run.\n")) return "nothing can be written below " + utf8(dir);
    std::string wrong; const fs::path with = ready(exe, own, wrong); if (!wrong.empty()) return wrong;
    const Ran r = run_unseen(with, L"--headless \"disc/PS3_GAME/USRDIR/EBOOT.BIN\"", dir, own, game, 90000); fs::remove(inside, e); log("%s: RPCS3 said: %s", name.c_str(), r.said.c_str()); if (!r.started) return "RPCS3 could not be started: " + utf8(exe); if (r.slow) return "RPCS3 did not answer within 90 seconds. Start it once by itself, answer what it asks, close it and start the game again";
    if (r.said.find("install failed") != r.said.npos || !is_dir(game / k.folder) || (k.patch && !k.version.empty() && texts_of(game / k.folder / "PARAM.SFO")["APP_VER"] != k.version)) return name + ": RPCS3 could not install it" + (k.needs.empty() ? "" : ". It wants version " + short_version(k.needs) + " to be there first: put that package into the folder too"); return {};
}
#else
struct Waiting { explicit Waiting(const std::wstring&) {} }; static void tell(const std::string&) {}      // Linux: folders are taken, packages are not unpacked there yet
static fs::path rpcs3(const fs::path&, bool = true) { return {}; }
static std::string unpack(const fs::path&, const BroughtPackage& k, const fs::path&, const std::string&, int) { return utf8(k.at.filename()) + ": packages cannot be unpacked on this system yet"; }
#endif

// ---- taking it in
static bool brings_program(const fs::path& folder) { return is_file(folder / "USRDIR/EBOOT.BIN"); }
enum class About { KEEP, REPLACE, NEVER };                             // PARAM.SFO, what a folder says about itself: a DLC leaves the one that is there, an update brings its own, and beside the port's update there is none
static std::vector<std::string> left_out;                              // files that need a licence which is not there, by their content, since take_in began with a package or folder
// Licences of DLC: NAME.rap in "updates or DLC", 16 bytes, NAME = the content that it is for. What a licence unlocks lies in user/unlocked/game/..., as the game's path below /dev_hdd0 (files.cpp opens it there); the locked file stays where a console has it.
// For a game that calls locked files damaged (locked_dlc_left_out) they wait in user/waiting/game/... until they are unlocked, whether there is a licence or not: so one that comes later finds them, and nothing has to be taken away again
struct Licence { fs::path at; std::string key; };                      // key: as that of a Thing
static std::map<std::string, std::vector<Licence>> licences;           // by the content, in small letters. There may be more than one file for it, and only one of them right
static bool only_locked;                                               // into() takes nothing but bought DLC
static size_t licence_files;                                           // that look() has met
static std::set<std::string> offered;                                  // the contents that lie in "updates or DLC", taken in or not
static std::string low(std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; }
static bool licence_for(const std::string& content) { return !content.empty() && licences.count(low(content)); }
static fs::path unlocked_at(const std::string& folder, const fs::path& in_it) { return from_utf8(paths.user) / "unlocked/game" / folder / in_it; }
static fs::path waits_at(const std::string& folder, const fs::path& in_it) { return from_utf8(paths.user) / "waiting/game" / folder / in_it; }
static bool is_unlocked(const std::string& folder, const fs::path& in_it, const fs::path& locked_file) { std::error_code a, b; const fs::path p = unlocked_at(folder, in_it); return is_file(p) && fs::last_write_time(p, a) == fs::last_write_time(locked_file, b) && !a && !b; }      // the plain file has the date of the locked one, so another one in its place is seen
static std::string into(const fs::path& from, const fs::path& to, About about, const fs::path& there = {}, u32* count = nullptr) {      // over what is there, as a console installs it; empty = done. there: what this folder has already is left out. All files are ready before the first one is replaced
    std::vector<std::pair<fs::path, fs::path>> v; std::string wrong; std::error_code e; for (auto i = fs::recursive_directory_iterator(from, e); !e && wrong.empty() && i != fs::recursive_directory_iterator(); i.increment(e)) {
        const fs::path r = i->path().lexically_relative(from); fs::path t = to / r; std::error_code x; if (!is_file(i->path()) || (!there.empty() && is_file(there / r)) || same_name(utf8(r.extension()), ".rap")) continue;
        if (locked_dlc_left_out && needs_licence(i->path())) { const std::string content = bought(i->path()).content, folder = to == from_utf8(paths.update) ? game_file().title_id : file_name(to); if (is_unlocked(folder, r, i->path())) continue; if (!licence_for(content)) left_out.push_back(content); t = waits_at(folder, r); } else if (only_locked) continue;      // bought DLC is the player's, also when it comes with the update
        const fs::path half = with(t, "~coming"); if (utf8(r) == "PARAM.SFO" && (about == About::NEVER || (about == About::KEEP && fs::exists(t, x)))) continue;
        fs::create_directories(t.parent_path(), x); if (!x) v.push_back({ half, t }), fs::copy_file(i->path(), half, fs::copy_options::overwrite_existing, x); if (x) wrong = utf8(t) + ": " + x.message(); else fs::permissions(half, fs::perms::owner_write, fs::perm_options::add, x); }
    if (e && wrong.empty()) wrong = utf8(from) + ": " + e.message(); for (auto& [half, t] : v) { std::error_code x; if (wrong.empty()) { if (is_file(t)) fs::permissions(t, fs::perms::owner_write, fs::perm_options::add, x); if (rename_it(half, t)) continue; wrong = utf8(t) + " is in use"; } fs::remove(half, x); }
    if (count) *count = (u32)v.size(); return wrong;
}
// The translated program is that of one version. The files of another one would not fit it, so an update that brings a program is taken only if it is the one that the port was made with
#ifdef TMX_SPLIT
static const char kAgain[] = "start the game with the Shift key held down: the setup opens, with the update in its line", kOutAgain[] = "hold Shift while you start the game and press \"Leave out\", or take it away here and let RecompLauncher prepare the game again";
#else                                                                  // built on this PC: no setup, and the start program picks the version (launcher/starter). It sees folders, not packages
static const char kAgain[] = "put it here as an unpacked folder and start the game again; its program with the update has to be built (build/runtime_update)", kOutAgain[] = "delete the folder game/update and take it away here";
#endif
static std::string other_program(const std::string& version) { const GameFile& g = game_file(); if (can_update() && !plays_update() && version == version_of(true).update_version) return "update " + short_version(version) + " brings a changed program of the game, and the game was made without it. To use it, " + (getenv("RECOMPLAUNCHER") ? "let RecompLauncher prepare the game again" : kAgain) + ". Until then the game stays as it is"; return "update " + (version.empty() ? "of an unknown version" : short_version(version)) + " brings a changed program of the game. This port was made from " + (g.has_update ? "update " + short_version(g.update_version) : "the game without an update") + ", so it has to be made again with that update; until then the game stays as it is"; }
static bool update_is_there() { const fs::path u = from_utf8(paths.update); return game_file().has_update && is_file(u / "PARAM.SFO") && (texts_of(u / "PARAM.SFO")["APP_VER"] == game_file().update_version || is_file(u / "USRDIR/EBOOT.BIN")); }
struct Thing { fs::path at; std::string key; bool package = false; BroughtPackage p; std::string folder; };      // key: how it is remembered: size, time and name
static std::string time_of(const fs::path& p) { std::error_code e; return std::to_string(fs::last_write_time(p, e).time_since_epoch().count()); }
static void look(const fs::path& d, const fs::path& root, int depth, std::vector<Thing>& v, std::vector<std::pair<std::string, std::string>>& odd) {
    const std::string& id = game_file().title_id; std::vector<fs::path> in; std::error_code e; for (auto i = fs::directory_iterator(d, fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) in.push_back(i->path()); std::sort(in.begin(), in.end());
    for (auto& p : in) {
        const std::string name = utf8(p.lexically_relative(root));
        if (is_file(p)) { std::error_code x; const std::string key = std::to_string(fs::file_size(p, x)) + " " + time_of(p) + " " + name, kind = utf8(p.extension()); for (const char* k : { ".zip", ".rar", ".7z" }) if (same_name(kind, k)) odd.push_back({ key, name + " is an archive: unpack it, and put the packages or folders in it here" }); if (same_name(kind, ".rap")) { if (fs::file_size(p, x) != 16) odd.push_back({ key, name + " is not a licence, or it is damaged: a licence has 16 bytes" }); else licence_files++, licences[low(utf8(p.stem()))].push_back({ p, key }); }
            if (!same_name(kind, ".pkg")) continue; Thing t; t.at = p; t.package = true; t.key = key; if (std::ifstream f(p, std::ios::binary); !f) odd.push_back({ "", name + " is in use by another program; the next start tries it again" }); else if (!read_package(p, t.p)) odd.push_back({ t.key, name + " is not a PlayStation 3 package, or it is damaged" }); else if (!same_name(t.p.title, id)) odd.push_back({ t.key, name + " belongs to another game or edition (" + t.p.title + "; this one is " + id + ")" }); else offered.insert(low(t.p.content)), v.push_back(std::move(t)); continue; }
        if (!is_dir(p) || fs::is_symlink(p, e)) continue; const bool sfo = is_file(p / "PARAM.SFO"); if (!sfo && !is_dir(p / "USRDIR")) { if (is_dir(p / "PS3_GAME")) continue; if (!depth) continue; const size_t was = v.size() + odd.size() + licence_files; look(p, root, depth - 1, v, odd); if (p.parent_path() == root && v.size() + odd.size() + licence_files == was && !fs::is_empty(p, e)) odd.push_back({ "nothing in " + time_of(p) + " " + name, name + " holds no package (.pkg), no licence (.rap) and no folder of the game: a folder needs PARAM.SFO or USRDIR in it" }); continue; }
        u64 bytes = 0, files = 0; std::string newest; for (auto i = fs::recursive_directory_iterator(p, fs::directory_options::skip_permission_denied, e); !e && i != fs::recursive_directory_iterator(); i.increment(e)) { std::error_code x; if (!i->is_regular_file(x)) continue; if (same_name(utf8(i->path().extension()), ".rap") && i->file_size(x) == 16) { const std::string n = utf8(i->path().lexically_relative(root)); licence_files++; licences[low(utf8(i->path().stem()))].push_back({ i->path(), "16 " + time_of(i->path()) + " " + n }); continue; } if (const std::string c = protected_content(i->path()); !c.empty()) offered.insert(low(c)); bytes += i->file_size(x); files++; if (const std::string t = time_of(i->path()); t.size() > newest.size() || (t.size() == newest.size() && t > newest)) newest = t; } e.clear();
        Thing t; t.at = p; t.key = std::to_string(bytes) + " " + std::to_string(files) + " " + newest + " " + name + "/"; auto s = texts_of(p / "PARAM.SFO"); const std::string own = file_name(p), title = s["TITLE_ID"]; if (s["CATEGORY"] == "DG") { odd.push_back({ t.key, name + " is the game itself, not an update or DLC" }); continue; }
        if (!title.empty() && !same_name(title, id) && !starts(own, id)) { odd.push_back({ t.key, name + " belongs to another game or edition (" + title + "; this one is " + id + ")" }); continue; } t.folder = starts(own, id) && good_folder(own) ? own : id; t.p.version = s["APP_VER"]; v.push_back(std::move(t));
    }
}
static std::string read_me() {
    const GameFile& g = game_file(); return "Updates and DLC for " + g.title + " (" + g.title_id + ")\r\n\r\nPut them into this folder before you start the game:\r\n  - packages (.pkg), with any name\r\n  - or folders that are unpacked already, such as " + g.title_id + " from RPCS3's dev_hdd0\\game\r\n  - and the licences (.rap) of the DLC, if it was bought: one file for each DLC\r\n\r\nDLC that was bought only works with its .rap files. Drop them into this same folder, beside the packages or folders\r\nof the DLC, and keep their names: the name says which DLC a file unlocks (such as UP0000-" + g.title_id + "_00-NAMEOFTHEDLC000.rap).\r\nThey can also be added later. Your own RPCS3 unlocks the DLC with them. Without its .rap file a DLC stays locked.\r\n\r\nThe game takes them in when it starts, each one once. The first time can take some minutes.\r\nPackages are encrypted: your own RPCS3 unpacks them. If it is not found by itself, you are asked for it.\r\n\r\n" + (can_update() ? "Update " + short_version(version_of(true).update_version) + " changes the game's program. The setup makes the game with it when it lies here; when it is added later, you are asked at the next start. With RecompLauncher, let it prepare the game again instead.\r\n" : "An update that changes the game's program only fits if this port was made with it. If not, you are told, and the game stays as it is. DLC in the same folder is not taken then: put it here as a package.\r\n") + "\r\nWhat was taken in stays in the game, also when you remove it here." + (can_update() ? std::string(" Only the update can go again: ") + kOutAgain + "." : "") + "\r\n";
}
static void take_in(const fs::path& root, std::vector<std::string>& good, std::vector<std::string>& bad) {
    std::error_code e; std::vector<Thing> all; std::vector<std::pair<std::string, std::string>> odd; licences.clear(); offered.clear(); look(root, root, 3, all, odd); const GameFile& g = game_file(); const fs::path note = from_utf8(paths.user) / "updates_and_dlc.txt", dir = fs::absolute("build/brought", e), games = from_utf8(paths.user) / "dev_hdd0/game", update = from_utf8(paths.update);
    std::string known_ = "\n" + slurp(note); auto seen = [&](const std::string& key) { return known_.find("\n" + key + "\n") != known_.npos; }; auto remember = [&](const std::string& key) { if (key.empty() || seen(key)) return; known_ += key + "\n"; spill(note, known_.substr(1)); };
    auto took = [&](const Thing& t) { remember(t.key); if (locked_dlc_left_out) remember("kept " + t.key); }; using Things = std::vector<Thing*>; auto finish = [&](const Things& v, const std::string& name, const std::string& wrong, bool for_good) { if (wrong.empty()) good.push_back(name); else bad.push_back(wrong); if (wrong.empty() && !left_out.empty()) bad.push_back(name + ": " + std::to_string(left_out.size()) + (left_out.size() == 1 ? " file of DLC needs" : " files of DLC need") + " the licence of the account that bought it: put the licence files (.rap) into \"updates or DLC\" too. Until then that content stays locked; everything else is in the game"); left_out.clear(); if (wrong.empty() || for_good) for (auto* t : v) took(*t); };      // what cannot fit is said once; what may work the next time is tried again
    for (auto& [key, why] : odd) if (key.empty() || !seen(key)) { bad.push_back(why); remember(key); }
    auto again = [&](const Thing& t) {                                // an earlier version of the port left its locked files out ("kept" is not noted): now that there is a licence, they are looked for. Of such a thing only they are taken: the rest is in the game, and may have been replaced since
        if (!locked_dlc_left_out || !seen(t.key) || seen("kept " + t.key)) return false; if (t.package) return licence_for(t.p.content) || std::any_of(licences.begin(), licences.end(), [&](auto& l) { return !offered.count(l.first) && l.first.find(low(g.title_id)) != l.first.npos; });
        if (same_name(t.folder, g.title_id) && brings_program(t.at) && !(g.has_update && t.p.version == g.update_version)) return false; std::error_code x; for (auto i = fs::recursive_directory_iterator(t.at, fs::directory_options::skip_permission_denied, x); !x && i != fs::recursive_directory_iterator(); i.increment(x)) if (is_file(i->path()) && licence_for(bought(i->path()).content)) return true; return false; };
    // ---- the updates among the packages, the oldest first. Each may need the one before, so those that were taken in already are unpacked again with a new one
    bool there = update_is_there(); Things steps, packs, folders; for (auto& t : all) { if (t.package && t.p.patch) steps.push_back(&t); else if (!seen(t.key) || again(t) || (!there && !t.package && same_name(t.folder, g.title_id) && g.has_update && t.p.version == g.update_version)) (t.package ? packs : folders).push_back(&t); } std::stable_sort(steps.begin(), steps.end(), [](Thing* a, Thing* b) { return a->p.version < b->p.version; });      // the update that fits is taken again while the game has none: it was refused when the version of the disc ran, or the player has deleted it
    const std::string most = g.has_update ? g.update_version : "99.99", have = g.has_update ? (there ? g.update_version : "") : texts_of(games / g.title_id / "PARAM.SFO")["APP_VER"];
    for (auto* t : steps) if (!seen(t->key)) { if (t->p.version > most) finish({ t }, "", "update " + short_version(t->p.version) + " is newer than the one that this port was made from (" + short_version(most) + "). The port has to be made again with it; until then the game stays as it is", true); else if (t->p.version <= have) log("updates and DLC: update %s is in the game already", t->p.version.c_str()), remember(t->key); }
    std::string top; for (auto* t : steps) if (t->p.version <= most && t->p.version > have && (!seen(t->key) || g.has_update)) top = t->p.version; steps.erase(std::remove_if(steps.begin(), steps.end(), [&](Thing* t) { return t->p.version > top; }), steps.end());      // top: the last one that is wanted
    if (g.has_update && !top.empty() && top != g.update_version) { bad.push_back("the game needs update " + short_version(g.update_version) + ", and only update " + short_version(top) + " is there: put that one into the folder too"); steps.clear(); }
    std::string waits = std::to_string(steps.size()) + " updates wait for another one, up to " + top; if (!steps.empty() && seen(waits)) log("updates and DLC: %s", waits.c_str()), steps.clear();      // said once, and tried again when there are more
    if (steps.empty() && packs.empty() && folders.empty()) return;
    fs::path exe; if (!steps.empty() || !packs.empty()) { exe = rpcs3(root);
#ifdef _WIN32
        if (exe.empty()) { bad.push_back("packages (.pkg) are encrypted and only RPCS3 can unpack them, but no rpcs3.exe was found. Put the way to it into " + utf8(fs::absolute(from_utf8(paths.user) / "rpcs3.txt", e)) + ", or put folders that are unpacked already into \"updates or DLC\""); steps.clear(); packs.clear(); }
#endif
    }
    Waiting w(L"Updates and DLC are being added to the game.\nThis happens once and can take some minutes."); remove_it(dir); int number = 0;
    while (!steps.empty()) {                                          // one after the other into the same folder. If one of them brings a program that does not fit, those before it are used
        std::string wrong; const fs::path at = dir / "update/dev_hdd0/game" / g.title_id; size_t n = 0; for (; n < steps.size(); n++) { if (wrong = unpack(exe, steps[n]->p, dir, "update", ++number); !wrong.empty() || (!g.has_update && brings_program(at))) break; }
        if (wrong.empty() && n < steps.size()) { finish(Things(steps.begin() + (std::ptrdiff_t)n, steps.end()), "", other_program(steps[n]->p.version), true); steps.resize(n); if (steps.empty() || steps.back()->p.version <= have) break; remove_it(dir / "update"); continue; }
        if (wrong.empty()) wrong = into(at, g.has_update ? update : games / g.title_id, About::REPLACE); if (n < steps.size() && !steps[n]->p.needs.empty() && (n ? steps[n - 1]->p.version : "") != steps[n]->p.needs) { remember(waits); if (!g.has_update) wrong += ". If it changes the program of the game, it cannot be used even then: this port was made from the game without an update"; }
        finish(steps, "update " + short_version(steps.back()->p.version), wrong, false); there = update_is_there(); break; }
    for (auto* t : packs) {
        only_locked = seen(t->key);
        const std::string tree = "dlc" + std::to_string(++number); std::string wrong = unpack(exe, t->p, dir, tree, number); bool for_good = false; const fs::path game = dir / tree / "dev_hdd0/game"; if (wrong.empty() && brings_program(game / g.title_id)) wrong = file_name(t->at) + ": " + other_program(t->p.version), for_good = true;
        if (wrong.empty()) wrong = into(game / t->p.folder, games / t->p.folder, g.has_update && same_name(t->p.folder, g.title_id) ? About::NEVER : About::KEEP); finish({ t }, file_name(t->at), wrong, for_good); remove_it(dir / tree); }
    for (auto* t : folders) {                                         // the folder of the game may hold an update, DLC or both
        only_locked = seen(t->key); const std::string name = utf8(t->at.lexically_relative(root)), &v = t->p.version; const fs::path to = games / t->folder; const bool own = same_name(t->folder, g.title_id), fits = own && g.has_update && v == g.update_version; if (fits && !there) only_locked = false; if (own && brings_program(t->at) && !fits && getenv("TMX_UPDATE_LEFT_OUT") && can_update() && !plays_update() && v == version_of(true).update_version) { log("updates and DLC: update %s was left out by the player", v.c_str()); remember(t->key); continue; }      // the setup or its question has settled it
        if (own && brings_program(t->at) && !fits) { finish({ t }, name, name + ": " + other_program(v) + ". If there is DLC in the same folder, it was not taken either: put it here as a package (.pkg), or as a folder with the files of the DLC alone", true); continue; }
        if (fits && !there) { finish({ t }, name, into(t->at, update, About::REPLACE), false); there = update_is_there(); continue; }
        if (fits) { u32 count = 0; const std::string wrong = into(t->at, to, About::NEVER, update, &count); if (wrong.empty() && !count) log("updates and DLC: %s is in the game already", name.c_str()), took(*t); else finish({ t }, name, wrong, false); continue; }
        const std::string now = own ? texts_of(to / "PARAM.SFO")["APP_VER"] : ""; finish({ t }, name, into(t->at, to, own && g.has_update ? About::NEVER : own && v > now ? About::REPLACE : About::KEEP, own && !v.empty() && v < now ? to : fs::path()), false); }
    only_locked = false; remove_it(dir);
}
// The files that need a licence and have one now: RPCS3 unlocks copies of them, in a folder of ours where the licences lie as it wants them. It says "done" also when it is not: what counts is the file it makes. Nothing of the player's is taken away when it fails
static void unlock(const fs::path& root, std::vector<std::string>& good, std::vector<std::string>& bad) {
    if (licences.empty()) return; std::error_code e; const GameFile& g = game_file(); const fs::path note = from_utf8(paths.user) / "updates_and_dlc.txt", games = from_utf8(paths.user) / "dev_hdd0/game", waiting = from_utf8(paths.user) / "waiting/game", dir = fs::absolute("build/brought", e), own = dir / "unlock", exdata = own / "dev_hdd0/home/00000001/exdata";
    std::string known_ = "\n" + slurp(note); auto seen = [&](const std::string& key) { return known_.find("\n" + key + "\n") != known_.npos; }; auto remember = [&](const std::string& key) { if (seen(key)) return; known_ += key + "\n"; spill(note, known_.substr(1)); };
    struct Job { fs::path file, plain, place; std::string content; u64 bytes; std::string stamp; bool done = false, given = false; std::string by, name; }; std::vector<Job> jobs; std::set<std::string> there;      // place: where a file that waits goes to when it is unlocked. there: contents that are in the game
    auto find = [&](const fs::path& d, const std::string& folder, bool waits, bool update = false) { std::error_code x; for (auto i = fs::recursive_directory_iterator(d, fs::directory_options::skip_permission_denied, x); !x && i != fs::recursive_directory_iterator(); i.increment(x)) { if (!is_file(i->path())) continue; std::error_code y; if (const std::string c = protected_content(i->path()); !c.empty()) there.insert(low(c)); const Bought b = bought(i->path()); if (!licence_for(b.content)) continue; const fs::path r = i->path().lexically_relative(d), plain = unlocked_at(folder, r); if (update && is_file(games / folder / r)) continue;      /* the game sees that one */ if (std::any_of(jobs.begin(), jobs.end(), [&](const Job& j) { return j.plain == plain; }) || (!waits && is_unlocked(folder, r, i->path()))) continue;
        jobs.push_back({ i->path(), plain, waits ? games / folder / r : fs::path(), low(b.content), b.bytes, std::to_string(fs::file_size(i->path(), y)) + " " + time_of(i->path()) + " " + folder + "/" + utf8(r) }); jobs.back().name = b.content; } };
    for (const bool waits : { true, false }) { std::error_code x; for (auto i = fs::directory_iterator(waits ? waiting : games, x); !x && i != fs::directory_iterator(); i.increment(x)) if (is_dir(i->path())) find(i->path(), file_name(i->path()), waits); } if (g.has_update) find(from_utf8(paths.update), g.title_id, false, true);
    std::string wrong; std::map<std::string, std::string> with_it; std::set<std::string> failed;      // the licence file that did it; contents of which a file failed now
#ifdef _WIN32
    if (!jobs.empty()) {
        const bool fresh = std::any_of(jobs.begin(), jobs.end(), [&](const Job& j) { return std::any_of(licences[j.content].begin(), licences[j.content].end(), [&](const Licence& l) { return known_.find("\nno use " + l.key + " | " + j.stamp + " | ") == known_.npos; }); });      // something that no RPCS3 has been tried with
        if (const fs::path exe = rpcs3(root, fresh); exe.empty()) { if (fresh) wrong = "DLC is unlocked with its licence (.rap) by RPCS3, but no rpcs3.exe was found. Put the way to it into " + utf8(fs::absolute(from_utf8(paths.user) / "rpcs3.txt", e)); }
        else {
            const std::string who = std::to_string(fs::file_size(exe, e)) + " " + time_of(exe); auto no_use = [&](const Licence& l, const Job& j) { return "no use " + l.key + " | " + j.stamp + " | " + who; };      // of a licence for a file, with this RPCS3: another one of the three is worth another try
            auto next = [&](const Job& j) -> const Licence* { for (auto& l : licences[j.content]) if (!seen(no_use(l, j))) return &l; return nullptr; }; bool any = false; for (auto& j : jobs) any |= next(j) != nullptr;
            if (any) {
                Waiting w(L"DLC is being unlocked with its licences.\nThis happens once."); std::error_code x; fs::create_directories(exdata, e); fs::create_directories(dir / "in", e); const fs::path with_ = ready(exe, own, wrong); std::map<std::string, u32> vain;
                for (size_t i = 0; i < jobs.size() && wrong.empty(); i++) if (next(jobs[i])) { const fs::path to = dir / "in" / (std::to_string(i) + ".edat"); fs::copy_file(jobs[i].file, to, fs::copy_options::overwrite_existing, x); if (x) wrong = utf8(jobs[i].file) + " could not be copied: " + x.message(); else jobs[i].given = true; }
                while (wrong.empty()) {                              // it stops at the first file that it cannot unlock: those after it are given to it again, and that one with another licence of the same name
                    std::vector<size_t> now; std::map<std::string, const Licence*> use; std::map<std::string, std::string> named; std::wstring words = L"--headless"; for (size_t i = 0; i < jobs.size() && now.size() < 500; i++) { const Job& j = jobs[i]; if (!j.given || j.done) continue; const Licence* l = next(j); if (!l || (use.count(j.content) && use[j.content] != l)) continue; use[j.content] = l; named[j.content] = j.name; now.push_back(i); words += L" --decrypt in/" + std::to_wstring(i) + L".edat"; }
                    if (now.empty()) break; for (auto& [content, l] : use) { const fs::path to = exdata / (named[content] + ".rap"); std::ofstream(to, std::ios::binary) << slurp(l->at); }
                    const Ran ran = run_unseen(with_, words, dir, own, dir / "in", 90000); if (!ran.started) { wrong = "RPCS3 could not be started: " + utf8(exe); break; } if (ran.slow) { wrong = "RPCS3 did not answer within 90 seconds. Start it once by itself, answer what it asks, close it and start the game again"; break; } if (ran.code) { wrong = "RPCS3 ended with an error (" + std::to_string(ran.code) + ") while it unlocked DLC. The next start tries it again"; log("DLC: RPCS3 said: %s", ran.said.c_str()); break; }
                    for (size_t i : now) { Job& j = jobs[i]; const fs::path made = dir / "in" / (std::to_string(i) + ".edat.unedat"), half = with(j.plain, "~coming"); const Licence* l = use[j.content]; if (is_file(made) && fs::file_size(made, x) != j.bytes) { wrong = "RPCS3 has made only a part of " + utf8(j.file) + ". Is the disk full? The next start tries it again"; break; }
                        if (!is_file(made)) { log("DLC: RPCS3 could not unlock %s with %s", utf8(j.file).c_str(), utf8(l->at).c_str()); failed.insert(j.content); remember(no_use(*l, j)); if (++vain[j.content] >= 3 && !with_it.count(j.content)) for (auto& o : jobs) if (o.content == j.content) remember(no_use(*l, o)); break; }      // three files of a DLC and none was unlocked: the rest is not tried
                        fs::create_directories(j.plain.parent_path(), x); fs::copy_file(made, half, fs::copy_options::overwrite_existing, x); if (!x) fs::last_write_time(half, fs::last_write_time(j.file, x), x); if (x || !rename_it(half, j.plain)) { wrong = utf8(j.plain) + " cannot be written"; break; }
                        if (!j.place.empty()) { fs::create_directories(j.place.parent_path(), x); if (is_file(j.place)) fs::permissions(j.place, fs::perms::owner_write, fs::perm_options::add, x); if (!rename_it(j.file, j.place)) { wrong = utf8(j.place) + " cannot be written"; break; } for (fs::path p = j.file.parent_path(); p != waiting && p.has_parent_path(); p = p.parent_path()) { std::error_code y; if (!fs::is_empty(p, y) || y || !fs::remove(p, y)) break; } }
                        j.done = true; j.by = l->key; with_it[j.content] = file_name(l->at); }
                    for (auto& [content, l] : use) if (const auto w = with_it.find(content); w != with_it.end() && w->second == file_name(l->at)) { auto& v = licences[content]; const std::string key = l->key; if (std::any_of(jobs.begin(), jobs.end(), [&](const Job& j) { return j.done && j.content == content && j.by == key; })) std::stable_partition(v.begin(), v.end(), [&](const Licence& k) { return k.key == key; }); }      // the one that worked is tried first for the others
                }
                remove_it(dir);
            }
        }
    }
#else
    if (!jobs.empty()) wrong = "DLC cannot be unlocked on this system yet";
#endif
    if (!wrong.empty()) bad.push_back(wrong); for (auto& [content, file] : with_it) good.push_back("the DLC of the licence " + file);
    for (auto& content : failed) if (std::any_of(jobs.begin(), jobs.end(), [&](const Job& j) { return j.content == content && !j.done; })) bad.push_back(file_name(licences[content].front().at) + ": RPCS3 could not unlock " + (with_it.count(content) ? "all of the DLC" : "the DLC") + " with this licence. The licence or the DLC may be damaged, the licence may be for something else, this DLC may need a key that only the game has, or RPCS3 is too old. It is tried again when one of them is another one");
    for (auto& [content, v] : licences) if (!there.count(content) && !offered.count(content) && !seen("alone " + v.front().key) && content.find(low(g.title_id)) != content.npos) bad.push_back(file_name(v.front().at) + " is a licence, and the DLC that belongs to it is not there: put its package or folder here too"), remember("alone " + v.front().key);
}
void content_place() {
    const fs::path root = given(L"TMX_CONTENT"); if (root.empty()) return; std::error_code e; fs::create_directories(root, e); if (!is_dir(root)) { log("updates and DLC: the folder %s cannot be made: %s", utf8(root).c_str(), e.message().c_str()); return; } if (const std::string old = slurp(root / "READ ME.txt"); old.empty() || (old != read_me() && old.starts_with(read_me().substr(0, read_me().find('\r'))))) spill(root / "READ ME.txt", read_me());      // the text of an earlier version of the port is replaced
    std::vector<std::string> good, bad; OneAtATime one; if (std::error_code x; fs::exists("build/brought", x)) remove_it(fs::absolute("build/brought", x));      /* an earlier start was ended in the middle: copies of licences may lie there */ take_in(root, good, bad); unlock(root, good, bad); for (auto& s : good) log("updates and DLC: %s was added", s.c_str()); for (auto& s : bad) log("updates and DLC: NOT added: %s", s.c_str());
    if (!bad.empty()) { std::string s = good.empty() ? "" : "Added to the game: " + std::to_string(good.size()) + "\n\n"; s += "Not added to the game:\n"; for (auto& x : bad) s += "\n- " + x + "."; tell(s + "\n\nThe game starts without it."); }
}
}
