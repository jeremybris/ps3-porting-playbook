#include "sources.h"
#include "stand_in.h"
#include "../../runtime/src/rpcs3_drive.h"
#include "chd.h"
#include <algorithm>
#include <cstring>
#include <iterator>
#include <windows.h>
#include <bcrypt.h>
#include <shlobj.h>
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "advapi32.lib")
namespace tmx::ui {
const std::string& title_id() { return game_file().title_id; } std::string update_number() { return short_version(with_update().update_version); } std::string system_number() { return short_version(game_file().system_version); }
std::string in_words(size_t n) { static const char* const w[] = { "no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve" }; return n < std::size(w) ? w[n] : std::to_string(n); }
const GameFile& with_update() { return can_update() ? version_of(true) : game_file(); } bool optional_update() { return can_update(); } bool without_update() { return !with_update().has_update; }
std::string listed(const std::vector<std::string>& v) { std::string s; for (size_t i = 0; i < v.size(); i++) s += (!i ? "" : i + 1 < v.size() ? ", " : " and ") + v[i]; return s; }
bool other_edition(const std::string& title) { for (auto& x : game_file().other_editions) if (title.find(x) != title.npos) return true; return false; }
std::wstring program_name() { return fs::u8path(game_file().program).wstring(); }
std::string utf8(const fs::path& p) { auto u = p.u8string(); return { u.begin(), u.end() }; }
static bool slurp(const fs::path& p, std::string& o, size_t most = 1 << 20) { HANDLE h = CreateFileW(far_name(p).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false; o.resize(most); DWORD n = 0; bool ok = ReadFile(h, o.data(), (DWORD)most, &n, nullptr); o.resize(n); CloseHandle(h); return ok; }
static uint64_t size_of(const fs::path& p) { std::error_code e; auto n = fs::file_size(far_name(p), e); return e ? 0 : n; }
static bool is_file(const fs::path& p) { std::error_code e; return fs::is_regular_file(far_name(p), e); } static bool is_dir(const fs::path& p) { std::error_code e; return fs::is_directory(far_name(p), e); }
static bool ends_in(const fs::path& p, const char* x) { return !_stricmp(utf8(p.extension()).c_str(), x); }
static uint32_t le(const void* p, int n) { uint32_t v = 0; memcpy(&v, p, n); return v; }
std::map<std::string, std::string> read_sfo(const std::string& b) {
    std::map<std::string, std::string> r; if (b.size() < 20 || memcmp(b.data(), "\0PSF", 4)) return r; uint32_t keys = le(&b[8], 4), data = le(&b[12], 4), n = le(&b[16], 4);
    for (uint32_t i = 0; i < n && 20 + 16 * (size_t)i + 16 <= b.size(); i++) { const char* e = &b[20 + 16 * i]; uint64_t k = (uint64_t)keys + le(e, 2), v = (uint64_t)data + le(e + 12, 4), len = le(e + 4, 4); if (k >= b.size() || v + len > b.size()) continue; std::string name(b.c_str() + k, strnlen(&b[k], b.size() - k)); r[name] = le(e + 2, 2) == 0x404 && len == 4 ? std::to_string(le(&b[v], 4)) : std::string(&b[v], strnlen(&b[v], len)); } return r;
}
std::string sha1_of(const fs::path& p, const std::function<bool(uint64_t)>& step, uint64_t without) {
    HANDLE h = CreateFileW(far_name(p).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr); if (h == INVALID_HANDLE_VALUE) return {}; BCRYPT_HASH_HANDLE x = nullptr; if (BCryptCreateHash(BCRYPT_SHA1_ALG_HANDLE, &x, nullptr, 0, nullptr, 0, 0)) { CloseHandle(h); return {}; }
    LARGE_INTEGER size{}; GetFileSizeEx(h, &size); const uint64_t last = without ? std::max<int64_t>(0, size.QuadPart - (int64_t)without) : UINT64_MAX;
    std::vector<uint8_t> b(1 << 20); bool ok = true; uint64_t at = 0; for (;;) { DWORD n = 0; if (!ReadFile(h, b.data(), (DWORD)std::min<uint64_t>(b.size(), last - at), &n, nullptr)) { ok = false; break; } if (!n) break; BCryptHashData(x, b.data(), n, 0); at += n; if (step && !step(at)) { ok = false; break; } } uint8_t d[20]; BCryptFinishHash(x, d, 20, 0); BCryptDestroyHash(x); CloseHandle(h); std::string s; char t[3]; for (uint8_t v : d) { snprintf(t, 3, "%02x", v); s += t; } return ok ? s : std::string();
}
// ---- the libraries of the system software. Those of 4.92 and 4.93 differ in the number of the version only
static bool pair() { return system_number() == "4.92" || system_number() == "4.93"; }
bool tested_system(const std::string& v) { return v == system_number() || (pair() && (v == "4.92" || v == "4.93")); } std::string tested_systems(const char* between) { return pair() ? std::string("4.92") + between + "4.93" : system_number(); }
static uint32_t word_at(const std::string& b, size_t i) { auto* p = (const uint8_t*)&b[i]; return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static std::string sha1_in(const std::string& b) { uint8_t d[20]; if (BCryptHash(BCRYPT_SHA1_ALG_HANDLE, nullptr, 0, (PUCHAR)b.data(), (ULONG)b.size(), d, 20)) return {}; std::string s; char t[3]; for (uint8_t v : d) { snprintf(t, 3, "%02x", v); s += t; } return s; }
Library library_kind(std::string& b, const std::string& sha) {
    if (sha1_in(b) == sha) return Library::AS_TESTED; if (b.size() < 0x1000 || memcmp(b.data(), "\x7f" "ELF\2\2\1", 7) || memcmp(&b[16], "\xff\xa4\0\x15", 4)) return Library::NONE;
    // The version is a number like 0x493000, made by two instructions: lis R, 0x49 and ori R, R, 0x3000. Which one it is: the one that is made most often. Then the number of the version that was tested is put in its place everywhere, and the sum says whether that was all
    std::map<uint32_t, std::vector<std::pair<size_t, size_t>>> made; std::vector<size_t> high(32); std::vector<uint32_t> value(32);
    for (size_t i = 0; i + 4 <= b.size(); i += 4) { uint32_t w = word_at(b, i), d = w >> 21 & 31, a = w >> 16 & 31, n = w & 0xFFFF; if (w >> 26 == 15 && !a) { high[d] = i; value[d] = n; } else if (w >> 26 == 24 && d == a && value[a] >= 0x30 && value[a] < 0x100 && !(n & 0xFFF) && i - high[a] < 256) made[value[a] << 16 | n].push_back({ high[a], i }); }
    auto most = std::max_element(made.begin(), made.end(), [](auto& x, auto& y) { return x.second.size() < y.second.size(); }); if (most == made.end()) return Library::OTHER;
    const std::string v = game_file().system_version; const auto digit = [&](size_t i) { return v[i] - '0'; }; const char high_ = (char)(digit(1) << 4 | digit(3)), low_ = (char)(digit(4) << 4); std::string c = b; for (auto [h, l] : most->second) c[h + 2] = 0, c[h + 3] = high_, c[l + 2] = low_, c[l + 3] = 0;      // "04.92": 0x49, 0x2000
    if (sha1_in(c) != sha) return Library::OTHER; b = std::move(c); return Library::SAME;
}
// ---- disc images
void Image::close() { disc_chd_close(chd); chd = nullptr; if (handle) CloseHandle(handle); handle = nullptr; } Image::~Image() { close(); }
static int from_file(void* handle, uint64_t at, void* to, size_t n) { while (n) { OVERLAPPED o{}; o.Offset = (DWORD)at; o.OffsetHigh = (DWORD)(at >> 32); DWORD got = 0, want = (DWORD)std::min<size_t>(n, 1 << 26); if (!ReadFile(handle, to, want, &got, &o) || !got) return 0; at += got; n -= got; to = (char*)to + got; } return 1; }
bool Image::raw(uint64_t at, void* to, size_t n) { return chd ? disc_chd_read(chd, at, to, n) : from_file(handle, at, to, n); }
static std::string wide_name(const uint8_t* p, int bytes) {           // a name of the second list: UTF-16, the big end first
    std::wstring w; for (int k = 0; k + 1 < bytes; k += 2) w += (wchar_t)(p[k] << 8 | p[k + 1]); const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s((size_t)n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr); return s;
}
bool Image::folder(uint32_t sector, uint32_t bytes, const std::string& path, int depth) {
    if (depth > 12 || bytes > 64 << 20) return false; std::vector<uint8_t> d(bytes); if (!raw((uint64_t)sector * 2048, d.data(), bytes)) return false;
    for (size_t at = 0; at + 33 < d.size();) {
        uint8_t len = d[at]; if (!len) { at = (at / 2048 + 1) * 2048; continue; } if (len < 34 || at + len > d.size()) return false; const uint8_t* e = &d[at]; at += len; uint32_t where = le(e + 2, 4), size = le(e + 10, 4); uint8_t flags = e[25], n = e[32]; if (33 + n > len) return false; if (n == 1 && e[33] <= 1) continue;
        std::string name = wide ? wide_name(e + 33, n) : std::string((const char*)e + 33, n); if (size_t c = name.find(';'); c != name.npos) name.resize(c); if (!name.empty() && name.back() == '.' && !(flags & 2)) name.pop_back(); std::string full = path + name; if (name.find_first_of("/\\:") != name.npos || name == "..") return false;
        if (flags & 2) { if (head && full != "PS3_GAME") continue; if (!folder(where, size, full + "/", depth + 1)) return false; continue; } if (full.compare(0, 11, "PS3_UPDATE/")) end = std::max(end, (uint64_t)where * 2048 + size); if (!files.empty() && files.back().path == full) { files.back().pieces.push_back({ (uint64_t)where * 2048, size }); files.back().bytes += size; } else files.push_back({ full, size, { { (uint64_t)where * 2048, size } } });
    } return true;
}
bool Image::open(const fs::path& p, bool only_head) {
    files.clear(); head = only_head; end = size = 0; close(); handle = CreateFileW(far_name(p).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (handle == INVALID_HANDLE_VALUE) { handle = nullptr; error = "The disc image cannot be opened."; return false; }
    LARGE_INTEGER long_{}; GetFileSizeEx(handle, &long_); size = (uint64_t)long_.QuadPart; char magic[8];
    if (from_file(handle, 0, magic, 8) && disc_chd_is(magic, 8)) { int why = 0; chd = disc_chd_open(from_file, handle, size, &why); if (!chd) { error = why == DISC_CHD_OTHER_KIND ? "This CHD file is not one that can be used. It has to be made from the decrypted .iso with \"chdman createdvd\", and whole in itself." : why == DISC_CHD_NO_MEMORY ? "There is not enough memory to open this CHD file." : "This CHD file is damaged or not complete."; return false; } size = disc_chd_bytes(chd); }
    uint8_t v[2048]; if (!raw(16 * 2048, v, 2048) || memcmp(v + 1, "CD001", 5) || v[0] != 1) { error = "This file is not a disc image."; return false; } if (!folder(le(v + 156 + 2, 4), le(v + 156 + 10, 4), "", 0)) { error = "The disc image is damaged: its list of files cannot be read."; return false; }
    // The first list may have capitals only. The second one (Joliet) has the names as they were written: only the spelling is taken from it, and only for the same data
    std::vector<File> first; first.swap(files); const uint64_t last = end; auto low = [](std::string x) { for (char& c : x) if (c >= 'A' && c <= 'Z') c += 32; return x; }; auto place = [](const File& f) { return std::pair(f.pieces[0].at, f.bytes); };
    for (uint64_t k = 17; k < 32; k++) {
        if (!raw(k * 2048, v, 2048) || memcmp(v + 1, "CD001", 5) || v[0] == 255) break; if (v[0] != 2 || v[88] != '%' || v[89] != '/') continue; wide = true; const bool whole = folder(le(v + 156 + 2, 4), le(v + 156 + 10, 4), "", 0); wide = false; if (!whole) break;
        std::map<std::string, const File*> second; for (auto& f : files) second[low(f.path)] = &f; std::map<std::string, std::string> folders; std::vector<File*> others; std::map<std::pair<uint64_t, uint64_t>, std::pair<std::vector<File*>, std::vector<const File*>>> changed;
        for (auto& f : first) { auto i = second.find(low(f.path)); if (i == second.end() || place(*i->second) != place(f)) { others.push_back(&f); if (f.bytes && i == second.end()) changed[place(f)].first.push_back(&f); continue; } f.path = i->second->path; second.erase(i); for (size_t k = 0; (k = f.path.find('/', k)) != f.path.npos; k++) folders.emplace(low(f.path.substr(0, k)), f.path.substr(0, k)); }
        // A name that the first list could not hold (by the standard it has one dot: VOICE.ENGLISH.PWS becomes VOICE_ENGLISH.PWS) is known by the place of its data, if exactly one file of each list is there. The second list cuts names off at 64 letters: a shorter name is not the better one, nor is one with letters that are none (EF BF BD)
        for (auto& [name, f] : second) if (auto i = changed.find(place(*f)); i != changed.end()) i->second.second.push_back(f);
        for (auto& [at, both] : changed) { auto& [ours, theirs] = both; if (ours.size() == 1 && theirs.size() == 1 && theirs[0]->path.size() >= ours[0]->path.size() && theirs[0]->path.find("\xEF\xBF\xBD") == std::string::npos) { File* f = ours[0]; f->path = theirs[0]->path; for (size_t k = 0; (k = f->path.find('/', k)) != f->path.npos; k++) folders.emplace(low(f->path.substr(0, k)), f->path.substr(0, k)); std::erase(others, f); } }
        for (File* f : others) for (size_t k = f->path.rfind('/'); k != f->path.npos && k; k = f->path.rfind('/', k - 1)) if (auto i = folders.find(low(f->path.substr(0, k))); i != folders.end()) { f->path.replace(0, k, i->second); break; }      // a file with another name in the second list: its folder is spelled like that of its neighbours, or the first file of a folder would name it for all
        break;
    }
    files.swap(first); end = last; return true;
}
const Image::File* Image::find(const std::string& p) const { for (auto& f : files) if (!_stricmp(f.path.c_str(), p.c_str())) return &f; return nullptr; }
bool Image::read(const File& f, uint64_t at, void* to, size_t n) { for (auto& p : f.pieces) { if (at >= p.bytes) { at -= p.bytes; continue; } size_t k = (size_t)std::min<uint64_t>(n, p.bytes - at); if (!raw(p.at + at, to, k)) return false; to = (char*)to + k; n -= k; at = 0; if (!n) return true; } return !n; }
// ---- the disc
static const char kTooLong[] = "The names of the folders above it are too long for Windows. Move it nearer to the beginning of the drive, for example to D:\\Games.";
static std::string which(std::map<std::string, std::string>& s) { return s["TITLE_ID"] + (s["TITLE"].empty() ? "" : " (" + s["TITLE"] + ")"); }
static bool about_disc(std::map<std::string, std::string> s, Found& f) {
    if (s.empty()) { f.message = f.image ? "This disc image is encrypted: this program can see that it is a PlayStation 3 disc, but not read what is in it. A decrypted copy of your disc is needed: an .iso or .chd, or a folder with PS3_GAME in it. The program that copied your disc can usually save it decrypted too." : "PS3_GAME\\PARAM.SFO cannot be read: the copy is not complete."; return false; } std::string id = s["TITLE_ID"];
    if (id != title_id()) { f.id = id; f.message = (other_edition(s["TITLE"]) ? "This is another edition of " + game_file().title + ": " : "This is another game: ") + which(s) + ". The port is made from " + game_file().edition + ", " + title_id() + ", and works only with that one."; return false; } f.id = id; return true;
}
bool store_edition(const fs::path& d, Found& f) {
    std::string b; if (!is_dir(d / "USRDIR") || !slurp(d / "PARAM.SFO", b)) return false; auto s = read_sfo(b); if (s["CATEGORY"] != "HG" || s["TITLE_ID"] == title_id() || !other_edition(s["TITLE"])) return false;      // HG: a game on the hard disk. An update of a disc game has GD
    f = {}; f.id = s["TITLE_ID"]; f.message = "This is another edition of " + game_file().title + ": " + f.id + ", from the PlayStation Store. The port is made from the disc of " + game_file().edition + ", " + title_id() + ", and works only with that one."; return true;
}
// GameFile::samples: files that are always there; every one of the disc's is looked at when it is copied
// PS3_DISC.SFB can be read even on an encrypted disc: the title id stands in it, with a - in the middle
static std::string sfb_id(Image& i) { auto* f = i.find("PS3_DISC.SFB"); std::string b(0x230, 0); if (!f || f->bytes < b.size() || !i.read(*f, 0, b.data(), b.size()) || b.compare(0, 4, ".SFB")) return {}; std::string v(b.c_str() + 0x220, strnlen(b.c_str() + 0x220, 16)); std::erase(v, '-'); return v.size() == 9 ? v : std::string(); }
// Files that the game looks for, of any size, for there are several pressings of a disc. GameFile::needed: without one of them the game comes to a stop, so the copy is refused. GameFile::stand_ins: the game gets something else instead (runtime/src/stand_in.h), so the player is only told. A file that is there under its name with one dot is right; an empty one, as a copy that broke off leaves it, is as good as none
static bool not_all_there(const char* copy, Found& f, const std::function<bool(const std::string&)>& there) {      // false: refused, and f says why
    std::string other, blank; std::vector<std::string> seen; auto add = [](std::string& to, const std::string& k) { to += (to.empty() ? "" : ", ") + k.substr(k.rfind('/') + 1); };
    for (auto& k : game_file().needed) if (!there(k) && substitute(game_file(), k, there).what == Substitute::NONE) { f.message = k + " is missing or empty: the " + copy + " is damaged or not complete. The game cannot start without this file."; f.lacks = true; return false; }
    for (auto& k : game_file().stand_ins) { if (std::find(seen.begin(), seen.end(), k.path) != seen.end()) continue; seen.push_back(k.path); if (there(k.path)) continue; const Substitute x = substitute(game_file(), k.path, there);
        if (x.what == Substitute::NONE) { f.message = k.path + " is missing, and so is every file that could take its place: the " + copy + " is damaged or not complete."; f.lacks = true; return false; } f.missing += x.what != Substitute::RENAMED; if (x.what == Substitute::BORROWED) add(other, k.path); else if (x.what == Substitute::MADE) add(blank, k.path); }
    if (other.empty() && blank.empty()) return true; f.warning = true; f.help = "You can go on. For the whole game, copy your disc again."; f.message = std::string("The ") + copy + " is not complete, but the game can be played.";
    if (!other.empty()) f.message += " Another file of the disc takes the place of " + other + "."; if (!blank.empty()) f.message += " What is in these files will be missing in the game: " + blank + "."; return true;
}
static Found check_installed(const fs::path& p) {                     // GameFile::on_hard_disk: a game of the PlayStation Store, as RPCS3 has installed it. The same folder holds its update and DLC, if there are any
    Found f; if (p.empty()) return f; std::vector<fs::path> places; if (is_file(p)) { if (ends_in(p, ".pkg")) { f.message = "This is a package. Let RPCS3 install it (File, Install Packages), and choose RPCS3's hard disk: the folder dev_hdd0."; return f; } for (fs::path q = p.parent_path(); places.size() < 3 && !q.empty(); q = q.parent_path()) places.push_back(q); } else if (!is_dir(p)) { f.message = "This folder is not there any more."; return f; } else places = { p, p / title_id() };
    if (!_stricmp(utf8(p.filename()).c_str(), "USRDIR")) places.push_back(p.parent_path()); if (const fs::path d = drive_at(p); !d.empty()) places.push_back(d / "game" / title_id());
    for (auto& r : places) {
        std::string b; if (!slurp(r / "PARAM.SFO", b)) continue; auto s = read_sfo(b); if (s["TITLE_ID"] != title_id()) { if (f.message.empty() && r == p) f.id = s["TITLE_ID"], f.message = (other_edition(s["TITLE"]) ? "This is another edition of " + game_file().title + ": " : "This is another game: ") + which(s) + ". The port is made from " + game_file().edition + ", " + title_id() + ", and works only with that one."; continue; } f = {}; f.id = title_id();
        if (!rt::on_disk_whole(s["CATEGORY"])) { f.message = "This is what belongs to a disc, not the game itself. The port is made from " + game_file().edition + ", " + title_id() + ", as the PlayStation Store has it."; return f; } if (too_long(r, (size_t)game_file().longest_name)) { f.message = kTooLong; return f; }
        for (auto& k : game_file().samples) if (size_of(r / fs::u8path(k.path)) != k.bytes) { f.message = k.path + (is_file(r / fs::u8path(k.path)) ? " has another size than in the version that the port was made from" : " is missing") + ". Let RPCS3 install the game and its last update again."; return f; } if (!is_file(r / "USRDIR/EBOOT.BIN")) { f.message = "USRDIR\\EBOOT.BIN is missing: the game is not complete. Let RPCS3 install it again."; return f; }
        if (!not_all_there("copy", f, [&](const std::string& x) { return size_of(r / fs::u8path(x)) > 0; })) return f; f.at = r; f.ok = true; if (!f.warning) f.message = game_file().title + ", " + game_file().edition_short + " (" + title_id() + "): installed."; return f; }
    if (f.message.empty()) f.message = "The game is not in this folder. Choose the folder " + title_id() + " in dev_hdd0\\game, or RPCS3's folder."; return f;
}
Found check_disc(const fs::path& p) {
    if (game_file().on_hard_disk()) return check_installed(p); Found f; std::error_code e; if (p.empty()) return f; if (is_file(p)) {
        auto x = utf8(p.extension()); std::transform(x.begin(), x.end(), x.begin(), ::tolower); if (x == ".sfb" || x == ".sfo" || x == ".bin") { fs::path q = p.parent_path(); for (int i = 0; i < 3 && !q.empty(); i++, q = q.parent_path()) if (is_dir(q / "PS3_GAME")) return check_disc(q); }
        if (x == ".pkg") { f.message = "This is a package, not the disc. Choose the disc image or the folder with PS3_GAME."; return f; } f.image = true; Image i; if (!i.open(p)) { f.message = i.error; return f; } auto* s = i.find("PS3_GAME/PARAM.SFO"); if (!s) { f.message = "This disc image is not a PlayStation 3 disc: it has no PS3_GAME folder."; return f; }
        std::string b((size_t)std::min<uint64_t>(s->bytes, 1 << 16), 0); if (!i.read(*s, 0, b.data(), b.size())) { f.message = "The disc image ends too early: it is not complete."; return f; } if (!about_disc(read_sfo(b), f)) { if (f.id.empty()) f.id = sfb_id(i); return f; } if (i.size < i.end) { f.message = "The disc image ends too early: it is not complete."; return f; }
        for (auto& k : game_file().samples) { auto* q = i.find(k.path); if (!q || q->bytes != k.bytes) { f.message = k.path + (q ? " has another size than on the disc" : " is missing") + ": the disc image is damaged or not complete."; return f; } } if (!not_all_there("disc image", f, [&](const std::string& x) { auto* q = i.find(x); return q && q->bytes; })) return f; auto* q = i.find("PS3_GAME/USRDIR/EBOOT.BIN"); char m[4] = {}; if (!q || !i.read(*q, 0, m, 4) || memcmp(m, "SCE\0", 4)) { f.warning = false; f.help.clear(); f.missing = 0; f.message = "This disc image is encrypted: this program can see that it is a PlayStation 3 disc, but not read what is in it. A decrypted copy of your disc is needed: an .iso or .chd, or a folder with PS3_GAME in it. The program that copied your disc can usually save it decrypted too."; return f; }
        for (auto& k : i.files) if (k.path.compare(0, 11, "PS3_UPDATE/")) f.bytes += k.bytes; f.at = p; f.ok = true; if (!f.warning) f.message = game_file().title + ", " + game_file().edition_short + " (" + title_id() + "): a disc image."; return f;
    }
    if (!is_dir(p)) { f.message = "This folder is not there any more."; return f; } fs::path r = p; std::string n = utf8(r.filename()); if (is_dir(r / "PS3_GAME")) {} else if (!_stricmp(n.c_str(), "PS3_GAME")) r = r.parent_path(); else if (!_stricmp(n.c_str(), "USRDIR") && !_stricmp(utf8(r.parent_path().filename()).c_str(), "PS3_GAME")) r = r.parent_path().parent_path();
    else { fs::path one; int found = 0; for (auto i = fs::directory_iterator(r, fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) if (std::error_code w; i->is_directory(w) && is_dir(i->path() / "PS3_GAME")) { std::string b; slurp(i->path() / "PS3_GAME/PARAM.SFO", b); if (read_sfo(b)["TITLE_ID"] == title_id()) one = i->path(), found++; } if (found != 1) { if (store_edition(r, f)) return f; f.message = is_file(r / "PARAM.SFO") && is_dir(r / "USRDIR") ? "This is an installed update or game, not a copy of the disc. Choose the folder that holds PS3_GAME." : "There is no PS3_GAME folder in it. Choose the folder that a copy of the disc was made into."; return f; } r = one; }
    std::string b; if (!slurp(r / "PS3_GAME/PARAM.SFO", b)) b.clear(); if (!about_disc(read_sfo(b), f)) return f; if (too_long(r, (size_t)game_file().longest_name)) { f.message = kTooLong; return f; } for (auto& k : game_file().samples) if (uint64_t s = size_of(r / fs::u8path(k.path)); s != k.bytes) { f.message = k.path + (is_file(r / fs::u8path(k.path)) ? " has another size than on the disc" : " is missing") + ": the copy is damaged or not complete. Copy the disc again."; return f; }
    if (!not_all_there("copy", f, [&](const std::string& x) { return size_of(r / fs::u8path(x)) > 0; })) return f;
    f.at = r; f.ok = true; if (!f.warning) f.message = game_file().title + ", " + game_file().edition_short + " (" + title_id() + "): a folder."; return f;
}
// ---- the update, installed (a folder with PARAM.SFO) or still in its packages (packages.cpp)
static std::string versions(std::vector<std::string> v) { for (auto& x : v) x = short_version(x); return listed(v); } static std::string all_versions() { std::vector<std::string> v; for (auto& p : with_update().packages) v.push_back(p.version); return versions(v); }
static bool one_package() { return with_update().packages.size() < 2; }
static Found check_packages(const fs::path& p) {                      // empty message: there are none of ours
    Found f; std::vector<fs::path> broken; auto all = packages_in(p, 3, &broken); Steps s = steps_of(all); if (s.use.empty()) { if (!all.empty()) f.id = all[0].title, f.message = all[0].title == title_id() ? "The packages here are not the update of the game." : all.size() > 1 ? "The packages here belong to other games, for example " + all[0].title + "." : "The package here belongs to another game: " + all[0].title + "."; return f; } f.id = title_id();
    if (!s.cut.empty()) f.message = s.cut; else if (!s.missing.empty()) f.message = "The update is not complete: " + versions(s.missing) + (s.missing.size() > 1 ? " are missing. " : " is missing. ") + (broken.empty() ? "All " + in_words(with_update().packages.size()) + " packages are needed, one after the other: " + all_versions() + "." : "\"" + utf8(broken[0].filename()) + "\" is damaged or was not downloaded to the end. Download it again."); else { f.ok = true; f.version = update_number(); f.at = p; f.packages = s.use; for (auto& x : s.use) f.bytes += x.bytes; f.message = "Version " + update_number() + (one_package() ? ", in its package. RPCS3 unpacks it during the installation." : ", in its " + in_words(with_update().packages.size()) + " packages. RPCS3 unpacks them during the installation."); } return f;
}
Found check_update(const fs::path& p) {
    Found f; const GameFile& own = with_update(); if (!own.has_update) { f.ok = true; return f; } if (p.empty()) { f.ok = optional_update(); return f; } if (is_file(p)) { Package k; if (!ends_in(p, ".pkg")) return check_update(p.parent_path()); if (!read_package(p, k)) { f.message = utf8(p.filename()) + " is not a package of the PlayStation 3, or it is damaged."; return f; } if (k.title != title_id()) { f.id = k.title; f.message = "This package belongs to another game: " + k.title + "."; return f; } return check_update(p.parent_path()); }
    std::vector<fs::path> places{ p, p / title_id(), p / "game" / title_id(), p / "dev_hdd0/game" / title_id() }; if (is_file(p / "rpcs3.exe")) places.push_back(rpcs3_drive(p / "rpcs3.exe", "/dev_hdd0/") / "game" / title_id()); if (!_stricmp(utf8(p.filename()).c_str(), "USRDIR")) places.push_back(p.parent_path()); Found wrong;
    for (auto& d : places) {
        std::string b; if (!slurp(d / "PARAM.SFO", b)) continue; auto s = read_sfo(b); if (s["TITLE_ID"] != title_id()) { if (d == p && wrong.message.empty()) { wrong.id = s["TITLE_ID"]; wrong.message = "This belongs to another game: " + which(s) + "."; } continue; } f.id = title_id(); if (s["APP_VER"] != own.update_version) { f.message = "This is version " + short_version(s["APP_VER"]) + (optional_update() ? ". The port can be made with " : ". The port needs ") + update_number() + ", the last update."; f.help = one_package() ? "Put its package (.pkg) into the folder, or let RPCS3 install it (File, Install Packages)." : "Put its " + in_words(own.packages.size()) + " packages (.pkg) into the folder, or let RPCS3 install them (File, Install Packages)."; wrong = f; f = {}; continue; }
        bool whole = true; for (auto& x : own.programs) if (x.place_of == "update") whole &= is_file(d / fs::u8path(x.from)); for (auto& x : own.update_must_have) whole &= is_file(d / fs::u8path(x.path)) && size_of(d / fs::u8path(x.path)) == x.bytes;
        if (!whole) { f.message = "Update " + update_number() + " is not complete: files are missing in USRDIR. Install it again."; wrong = f; f = {}; continue; }
        std::error_code e, x; for (auto i = fs::recursive_directory_iterator(d, fs::directory_options::skip_permission_denied, e); !e && i != fs::recursive_directory_iterator(); i.increment(e)) if (i->is_regular_file(x)) f.bytes += i->file_size(x); if (e) { f = {}; f.id = title_id(); f.message = "Update " + update_number() + " cannot be read to the end. Is it on a drive that was taken away?"; return f; } f.at = d; f.ok = true; f.version = update_number(); f.message = "Version " + update_number() + ", installed."; return f;
    }
    f = check_packages(p); if (f.ok || wrong.message.empty()) { if (f.message.empty()) f.message = "Update " + update_number() + " of " + title_id() + " is not in this folder. Choose RPCS3's folder, or the folder " + title_id() + " in dev_hdd0\\game."; return f; } return wrong;
}
// ---- what decrypts
const char* rpcs3_help(bool there) {
    return there ? "Free from Sony: on playstation.com, look for \"PS3 system software update\". Put the file PS3UPDAT.PUP into the folder as it is."
                 : "It decrypts the game's program on your PC, once: this port has no keys. Free from rpcs3.net. Put the file into the folder as it is.";
}
fs::path rpcs3_drive(const fs::path& exe, const char* device) {       // RPCS3 keeps it in config/vfs.yml, "$(EmulatorDir)" is its own folder
    fs::path root = exe.parent_path(); std::string name(device + 1, strlen(device) - 2), t; if (!slurp(root / "config/vfs.yml", t)) slurp(root / "vfs.yml", t); std::string key = std::string(device) + ":"; size_t a = t.find("\n" + key); if (a != t.npos) a++; else if (!t.compare(0, key.size(), key)) a = 0; if (a == t.npos) return root / name;
    size_t b = t.find('\n', a); std::string v = t.substr(a + key.size(), b == t.npos ? b : b - a - key.size()); auto trim = [&](const char* s) { size_t x = v.find_first_not_of(s), y = v.find_last_not_of(s); v = x == v.npos ? "" : v.substr(x, y - x + 1); }; trim(" \t\r"); trim("\"'"); const std::string own = "$(EmulatorDir)"; if (size_t i = v.find(own); i != v.npos) return root / fs::u8path(v.substr(i + own.size())); return v.empty() ? root / name : fs::u8path(v);
}
fs::path rpcs3_game(const fs::path& exe) {                            // lines of games.yml: "TITLE_ID: D:/PS3 Games/Name/"
    std::string t, key = std::string(title_id()) + ":"; for (const char* n : { "config/games.yml", "games.yml" }) if (slurp(exe.parent_path() / n, t)) break; for (size_t a = 0; a < t.size();) { size_t b = std::min(t.find('\n', a), t.size()); std::string l = t.substr(a, b - a); a = b + 1; if (l.compare(0, key.size(), key)) continue; l.erase(0, key.size()); size_t x = l.find_first_not_of(" \t\"'"), y = l.find_last_not_of(" \t\r\"'"); if (x == l.npos) return {}; fs::path at = fs::u8path(l.substr(x, y - x + 1)).lexically_normal(); return at.has_filename() || at == at.root_path() ? at : at.parent_path(); } return {};
}
static const char* const kRpcs3Folders[] = { "", "rpcs3", "Emulators", "Emulators/rpcs3", "Emulator", "Emulator/rpcs3", "Emulation/rpcs3", "Games/rpcs3" };
std::vector<fs::path> usual_places() {
    std::vector<fs::path> places; auto known = [&](REFKNOWNFOLDERID id) { PWSTR w = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &w))) places.push_back(w); CoTaskMemFree(w); }; known(FOLDERID_Desktop); known(FOLDERID_Documents); known(FOLDERID_Downloads); known(FOLDERID_ProgramFiles); known(FOLDERID_LocalAppData); known(FOLDERID_Profile); wchar_t d[] = L"A:\\"; DWORD drives = GetLogicalDrives(); for (int i = 0; i < 26; i++) { d[0] = L'A' + i; if (drives >> i & 1 && GetDriveTypeW(d) == DRIVE_FIXED) places.push_back(d); } return places;
}
// Windows notes the name of every program that a user starts, with the way to it. Of that list only the entries that end in rpcs3.exe are looked at: so one in an unusual folder is found too
static std::vector<fs::path> started_before() {
    std::vector<fs::path> v; HKEY k; if (getenv("TMX_LOOK_ONLY_HERE") || RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\Shell\\MuiCache", 0, KEY_READ, &k)) return v; static const std::wstring end = L"\\rpcs3.exe.friendlyappname"; std::vector<wchar_t> n(16384);
    for (DWORD i = 0;; i++) { DWORD l = (DWORD)n.size(); if (const LSTATUS r = RegEnumValueW(k, i, n.data(), &l, nullptr, nullptr, nullptr, nullptr); r == ERROR_MORE_DATA) continue; else if (r) break; const std::wstring s(n.data(), l); if (s.size() > end.size() && !_wcsicmp(s.c_str() + s.size() - end.size(), end.c_str())) v.push_back(s.substr(0, s.size() - end.size())); } RegCloseKey(k); return v;
}
std::vector<fs::path> all_rpcs3(const std::vector<fs::path>& places, const fs::path& not_below) {
    std::error_code e; std::vector<fs::path> v; auto add = [&](const fs::path& d) { const fs::path x = d / "rpcs3.exe"; if (!is_file(x)) return; if (!not_below.empty()) { const std::wstring a = fs::absolute(x, e).lexically_normal().wstring(), b = (fs::absolute(not_below, e).lexically_normal() / "").wstring(); if (a.size() > b.size() && !_wcsnicmp(a.c_str(), b.c_str(), b.size())) return; } if (std::none_of(v.begin(), v.end(), [&](auto& y) { std::error_code w; return fs::equivalent(x, y, w); })) v.push_back(x); };
    for (auto& p : places) for (const char* n : kRpcs3Folders) add(p / n); for (auto& p : places) for (auto i = fs::directory_iterator(p, fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) if (std::error_code w; !_wcsnicmp(i->path().filename().c_str(), L"rpcs3", 5) && i->is_directory(w)) add(i->path());
    for (auto& d : started_before()) add(d); return v;
}
fs::path rpcs3_of_player(const std::vector<fs::path>& places, const fs::path& not_below) {
    std::error_code e; const std::vector<fs::path> v = all_rpcs3(places, not_below);
    fs::path best; auto newest = fs::file_time_type::min(); for (auto& x : v) for (auto i = fs::directory_iterator(rpcs3_drive(x, "/dev_hdd0/") / "home", e); !e && i != fs::directory_iterator(); i.increment(e)) { std::error_code w; for (auto k = fs::directory_iterator(i->path() / "savedata", w); !w && k != fs::directory_iterator(); k.increment(w)) if (!_wcsnicmp(k->path().filename().c_str(), fs::u8path(title_id()).c_str(), 9) && is_file(k->path() / "PARAM.SFO")) { std::error_code t; if (const auto when = fs::last_write_time(k->path() / "PARAM.SFO", t); !t && (best.empty() || when > newest)) best = x, newest = when; } }
    if (best.empty() && !v.empty()) best = v[0]; return best.lexically_normal().make_preferred();
}
fs::path find_rpcs3(const std::vector<fs::path>& beside) {
    fs::path any; auto look = [&](const fs::path& d) -> fs::path { fs::path x = d / "rpcs3.exe"; if (!is_file(x)) return {}; if (check_decryption(x, nullptr).ok) return x; if (any.empty()) any = x; return {}; };      // one with the right system software is preferred
    for (fs::path p : beside) for (int i = 0; i < 6 && !p.empty(); i++) { if (auto r = look(p); !r.empty()) return r; for (const char* n : { "rpcs3", "RPCS3" }) if (auto r = look(p / n); !r.empty()) return r; if (p == p.root_path()) break; p = p.parent_path(); }
    if (getenv("TMX_LOOK_ONLY_HERE")) return any;                     // tests: not what else is on this PC
    const std::vector<fs::path> places = usual_places(); std::error_code e; for (auto& p : places) for (const char* n : kRpcs3Folders) if (auto r = look(p / n); !r.empty()) return r;
    for (auto& p : places) for (auto i = fs::directory_iterator(p, fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) if (std::error_code w; utf8(i->path().filename()).size() < 80 && !_strnicmp(utf8(i->path().filename()).c_str(), "rpcs3", 5) && i->is_directory(w)) if (auto r = look(i->path()); !r.empty()) return r;
    for (auto& d : started_before()) if (auto r = look(d); !r.empty()) return r; return any;
}
// ---- RPCS3's hard disk
fs::path drive_at(const fs::path& given) {
    if (given.empty()) return {}; std::error_code e; auto clean = [](fs::path p) { p = p.lexically_normal(); if (!p.has_filename() && p != p.root_path()) p = p.parent_path(); return p; }; auto of = [&](const fs::path& exe) { const fs::path d = clean(rpcs3_drive(exe, "/dev_hdd0/")); return is_dir(d) ? d : fs::path(); };
    fs::path p = clean(given); if (is_file(p)) { if (!_wcsicmp(p.filename().c_str(), L"rpcs3.exe")) return of(p); p = p.parent_path(); } if (!is_dir(p)) return {}; if (is_file(p / "rpcs3.exe")) return of(p / "rpcs3.exe");
    fs::path q = p; for (int i = 0; i < 5 && !q.empty(); i++, q = q.parent_path()) { if (!_wcsicmp(q.filename().c_str(), L"dev_hdd0")) return q; if (q == q.root_path()) break; } if (is_dir(p / "dev_hdd0")) return p / "dev_hdd0";
    q = p; for (int i = 0; i < 5 && !q.empty(); i++, q = q.parent_path()) { if (is_dir(q / "game") && is_dir(q / "home/00000001")) return q; if (q == q.root_path()) break; } return {};      // under another name: RPCS3 takes any folder for it (Virtual File System in its menu)
}
Drive look_at_drive(const fs::path& d) {
    Drive r; r.at = d; if (d.empty()) return r; const GameFile& own = with_update(); std::error_code e, x; for (auto i = fs::directory_iterator(d / "game", fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) {
        std::string b; const fs::path p = i->path(); if (!slurp(p / "PARAM.SFO", b)) continue; auto s = read_sfo(b); if (s["TITLE_ID"] != title_id() || s["CATEGORY"] == "DG") continue; if (rt::on_disk_whole(s["CATEGORY"])) { r.game |= game_file().on_hard_disk() && is_file(p / "USRDIR/EBOOT.BIN"); continue; } if (!rt::from_package(p)) continue;
        if (!_stricmp(utf8(p.filename()).c_str(), title_id().c_str()) && !s["APP_VER"].empty()) r.update = s["APP_VER"], r.fits = own.has_update && r.update == own.update_version; else r.content++; }
    e.clear(); std::string id = title_id(); for (auto u = fs::directory_iterator(d / "home", fs::directory_options::skip_permission_denied, e); !e && u != fs::directory_iterator(); u.increment(e)) { x.clear(); for (auto i = fs::directory_iterator(u->path() / "exdata", fs::directory_options::skip_permission_denied, x); !x && i != fs::directory_iterator(); i.increment(x)) { std::error_code w; if (ends_in(i->path(), ".rap") && i->file_size(w) == 16 && !w && utf8(i->path().filename()).find(id) != std::string::npos) r.licences++; } } return r;
}
Found check_drive(const fs::path& p) {
    Found f; if (p.empty()) { f.ok = true; return f; } const fs::path at = drive_at(p); if (at.empty()) { f.message = "RPCS3's hard disk was not found here."; f.help = "It is the folder dev_hdd0, mostly beside rpcs3.exe. RPCS3's own folder can be chosen too."; return f; }
    const Drive d = look_at_drive(at); f.at = at; f.ok = true; std::vector<std::string> v; if (d.game) v.push_back("the game itself"); if (!d.update.empty()) v.push_back("update " + short_version(d.update)); if (d.content) v.push_back(d.content > 1 ? in_words((size_t)d.content) + " folders with DLC" : "one folder with DLC"); if (d.licences) v.push_back(d.licences > 1 ? in_words((size_t)d.licences) + " licences" : "one licence");
    if (v.empty()) { f.warning = true; f.message = "Nothing is installed in it for this game (" + title_id() + ")."; f.help = "You can go on. What RPCS3 installs later is taken from there when the game starts."; return f; }
    f.message = "For this game it has " + listed(v) + ". It is only read."; if (!d.update.empty() && !d.fits) f.warning = true, f.help = "The port is made " + (with_update().has_update ? "with update " + update_number() : std::string("from the game without an update")) + ": update " + short_version(d.update) + " is not used, nor DLC that lies in the same folder."; return f;
}
fs::path find_drive(const std::vector<fs::path>& rpcs3s) { fs::path any; for (auto& x : rpcs3s) if (const Drive d = look_at_drive(drive_at(x)); d.any()) { if (d.fits || d.game) return d.at; if (any.empty()) any = d.at; } return any; }
static Found check_plain(const fs::path& dir, const GameFile& own, Decrypted d, Decrypted* out) {      // a folder with files that are decrypted already, those of this version
    Found f; std::vector<std::string> names; for (auto* x : own.plain()) names.push_back(utf8(fs::u8path(x->file).filename()));
    bool other = false; for (size_t i = 0; auto* x : own.plain()) {
        const std::string& n = names[i]; const bool library = i >= own.programs.size() && i < own.programs.size() + own.libraries.size(); const std::string what = i < own.programs.size() ? "program of " + (x->place_of == "update" ? "version " + update_number() : "the disc") : library ? "library of the PS3 system software" : "file from the " + x->place_of; i++;
        std::string there = n; if (!is_file(dir / fs::u8path(there)) && n.ends_with(".unedat")) there = n.substr(0, n.size() - 6) + "edat";      // the older name of what RPCS3 makes
        if (!is_file(dir / fs::u8path(there))) { f.message = n + " is missing in this folder. Choose rpcs3.exe, or a folder with " + listed(names) + "."; return f; }
        if (library) { std::string b; if (size_of(dir / fs::u8path(there)) > 64 << 20 || !slurp(dir / fs::u8path(there), b, 64 << 20)) { f.message = there + " cannot be read."; return f; } Library k = library_kind(b, x->sha1); if (k == Library::NONE) { f.message = there + " is not a decrypted library of the PS3 system software."; return f; } other |= k == Library::OTHER; }
        else if (std::string s = sha1_of(dir / fs::u8path(there)); s != x->sha1) { f.message = there + (s.empty() ? " cannot be read." : " is not the decrypted " + what + " this port needs."); return f; } d.files.push_back(dir / fs::u8path(there));
    }
    f.at = dir; f.ok = true; f.message = "The files are decrypted already."; if (other) f.warning = true, f.message += " Their system software is not " + tested_systems(" or ") + ", with which this port is made and tested: it may not work."; if (out) *out = d; return f;
}
Found check_decryption(const fs::path& p, Decrypted* out) {
    Found f; if (p.empty()) return f; Decrypted d; fs::path dir = is_file(p) ? p.parent_path() : p, exe = is_file(p) && !_stricmp(utf8(p.filename()).c_str(), "rpcs3.exe") ? p : is_dir(p) && is_file(p / "rpcs3.exe") ? p / "rpcs3.exe" : fs::path();
    if (!exe.empty()) {
        d.rpcs3 = exe; d.firmware = rpcs3_drive(exe, "/dev_flash/"); std::string v; bool there = true; for (auto& x : game_file().libraries) there &= is_file(d.firmware / fs::u8path(x.from)); if (!there) { f.at = exe; f.message = "RPCS3 has no PS3 system software yet."; f.help = rpcs3_help(true); return f; }
        slurp(d.firmware / "vsh/etc/version.txt", v); size_t a = v.find("release:"); v = a == v.npos ? "" : v.substr(a + 8, 5); d.system = v.size() < 5 ? "" : v.substr(v[0] == '0');
        f.at = exe; f.ok = true; f.message = "It decrypts the game's program, once. Nothing in it is changed."; if (!tested_system(d.system)) { f.warning = true; f.message = "It has PS3 system software " + (d.system.empty() ? "of an unknown version" : d.system) + ". This port is made and tested with " + tested_systems() + "; with another version it may not work."; f.help = "You can go on. If the game does not start or something is wrong in it, install version " + system_number() + " or a newer one in RPCS3 (free from playstation.com; File, Install Firmware) and open this setup again."; } if (out) *out = d; return f;
    }
    Found f2 = check_plain(dir, optional_update() ? version_of(false) : game_file(), d, out); if (f2.ok || !optional_update()) return f2; Decrypted u; if (Found g = check_plain(dir, version_of(true), d, &u); g.ok) { u.update = true; if (out) *out = u; return g; } return f2;
}
}
