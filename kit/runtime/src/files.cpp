// Files. The console's folders are these host folders:
//   /dev_bdvd                       game/disc       (read only)
//   a game of the hard disk (GameFile::on_hard_disk) has no disc: game/disc is /dev_hdd0/game/TITLE_ID
//   /dev_hdd0/game/TITLE_ID         game/update     (read only; if the game has one)
//   /app_home                       the folder of the program that runs: on the disc, or in the update if that brings the program
//   everything the game writes      user/dev_hdd0/..., user/dev_hdd1/...
//   /dev_hdd0/home/00000001         the folder that TMX_SAVES names, if it does (PROGRAM.exe: in Windows' "Saved Games"; brought.cpp)
// A file in user/ hides the one with the same name in game/, so the originals are never changed.
#include "tape.h"
#include "rt.h"
#include "game.h"
#include "stand_in.h"
#include <algorithm>
#include <filesystem>
#include <set>
#include <span>

namespace tmx::rt {
Paths paths; static const std::string& game_folder() { static const std::string f = folder_of_game(); return f; }
static std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n); return w; }
static std::string narrow(const wchar_t* w) { int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr); std::string s(n - 1, 0); WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr); return s; }
static bool starts(const std::string& s, const std::string& p) { return s.size() >= p.size() && !_strnicmp(s.c_str(), p.c_str(), p.size()) && (s.size() == p.size() || s[p.size()] == '/'); }
static std::string app_home() { const std::string& s = program_now().start; return s.substr(0, s.rfind('/')); }        // `start` of game.txt without the name. That a console does the same for a disc is concluded, not looked up
// one spelling for a guest path: no empty or dot parts, never above the root
static bool clean(const std::string& in, std::string& out) {
    std::vector<std::string> v; size_t i = 0; if (in.empty() || in[0] != '/') return false;
    while (i < in.size()) { size_t e = in.find('/', i); if (e == std::string::npos) e = in.size(); std::string p = in.substr(i, e - i); i = e + 1; if (p.empty() || p == ".") continue; if (p == "..") { if (v.empty()) return false; v.pop_back(); continue; } if (p.find_first_of("\\:*?\"<>|") != std::string::npos || p.back() == '.' || p.back() == ' ') return false; v.push_back(p); }
    out.clear(); for (auto& p : v) out += "/" + p; if (starts(out, "/app_home")) out = app_home() + out.substr(9); return true;
}
static bool exists(const std::wstring& w) { return GetFileAttributesW(w.c_str()) != INVALID_FILE_ATTRIBUTES; }
// A file that was cut for a disk that takes none above 4 GB: NAME.66600, NAME.66601 and so on lie there, and NAME does not. For the game it is NAME. Only for reading. This way of naming the pieces is that of tools for copying discs (read on a copy)
static std::wstring piece(const std::wstring& w, u32 k) { return w + L"." + std::to_wstring(66600 + k); }
static bool attributes(const std::wstring& w, WIN32_FILE_ATTRIBUTE_DATA& a) {      // like Windows' own, also for a cut file: the size is that of all pieces
    if (GetFileAttributesExW(w.c_str(), GetFileExInfoStandard, &a)) return true; DWORD e = GetLastError(); if (e != ERROR_FILE_NOT_FOUND || !GetFileAttributesExW(piece(w, 0).c_str(), GetFileExInfoStandard, &a) || a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { SetLastError(e); return false; }
    u64 n = 0; WIN32_FILE_ATTRIBUTE_DATA x = a; for (u32 k = 0;;) { n += (u64)x.nFileSizeHigh << 32 | x.nFileSizeLow; if (!GetFileAttributesExW(piece(w, ++k).c_str(), GetFileExInfoStandard, &x)) break; } a.nFileSizeHigh = (DWORD)(n >> 32); a.nFileSizeLow = (DWORD)n; return true;
}
struct Places { std::string own, original; };                         // where it may be: written by the game, and in the copy of the disc or update
// TMX_CACHE=FOLDER, for tests: the console's temporary drive (/dev_hdd1) lies there instead of in the player's folder, so that hundreds of runs do not write the same 700 MB again. Runs beside each other never share one: each takes the first of 1, 2, 3 .. that is free and holds it by an open file until it ends
static const std::string& temporary_drive() {
#ifdef _WIN32
    static const std::string place = [] { const char* e = getenv("TMX_CACHE"); if (e && *e) for (int i = 1; i <= 8; i++) { const std::string p = std::string(e) + "/" + std::to_string(i); CreateDirectoryA(e, nullptr); CreateDirectoryA(p.c_str(), nullptr); if (CreateFileA((p + "/in use").c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr) != INVALID_HANDLE_VALUE) { log("the temporary drive of the console: %s", p.c_str()); return p; } } return paths.user; }(); return place;
#else
    return paths.user;                                                 // not on Linux yet
#endif
}
static bool places(const std::string& guest, Places& p) {
    std::string s; if (!clean(guest, s)) return false; p = {};
    if (starts(s, "/dev_bdvd")) { if (game_file().on_hard_disk()) return false; p.original = paths.disc + s.substr(9); } else if (starts(s, "/dev_hdd0") || starts(s, "/dev_hdd1")) { static const std::string player = "/dev_hdd0/home/00000001"; p.own = !paths.saves.empty() && starts(s, player) ? paths.saves + s.substr(player.size()) : (starts(s, "/dev_hdd1") ? temporary_drive() : paths.user) + s; if (starts(s, game_folder())) { if (game_file().on_hard_disk()) p.original = paths.disc + s.substr(game_folder().size()); else if (game_file().has_update) p.original = paths.update + s.substr(game_folder().size()); }
        static const std::string installed = [] { const char* e = getenv("TMX_INSTALLED"); return std::string(e ? e : ""); }(); if (!installed.empty() && p.original.empty() && starts(s, "/dev_hdd0/game")) p.original = installed + s; }      // the second copy of split-screen (second.h) reads what the first one has installed, and what it writes itself lies in its own folder
    else if (starts(s, "/dev_flash") && s.size() > 11) { for (auto& d : game_file().data) if (d.place_of == "system" && s.substr(11) == d.from) { p.original = d.file; return true; } return false; }      // of the console's system software only what game.txt names as [data]
    else return false; return true;
}
static bool empty(const WIN32_FILE_ATTRIBUTE_DATA& a) { return !(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !a.nFileSizeHigh && !a.nFileSizeLow; }
// A file that the player's copy lacks (or has with nothing in it, as a copy that broke off leaves it) and that has a stand-in in game.txt (stand_in.h). `w` becomes the file that is read instead; what is made up has none. Only the disc, and only files that are named there
static const GameFile::StandIn* instead(const std::string& guest, std::wstring& w) {
    const GameFile& g = game_file(); std::string s; if ((g.stand_ins.empty() && g.needed.empty()) || !clean(guest, s)) return nullptr; const std::string top = g.on_hard_disk() ? game_folder() : "/dev_bdvd"; if (!starts(s, top) || s.size() < top.size() + 2) return nullptr; WIN32_FILE_ATTRIBUTE_DATA a; if (attributes(w, a)) { if (!empty(a)) return nullptr; } else if (const DWORD e = GetLastError(); e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return nullptr;
    const std::string path = s.substr(top.size() + 1); const Substitute x = substitute(g, path, [](const std::string& p) { WIN32_FILE_ATTRIBUTE_DATA b; return attributes(wide(paths.disc + "/" + p), b) && !(b.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !empty(b); }); if (x.what == Substitute::NONE) return nullptr;
    static std::set<std::string> told; static SRWLOCK l = SRWLOCK_INIT; AcquireSRWLockExclusive(&l); const bool first = told.insert(path).second; ReleaseSRWLockExclusive(&l);
    if (first) log("%s is not in this copy of the disc: %s", path.c_str(), x.what == Substitute::RENAMED ? ("it has the name " + x.from + " there").c_str() : x.what == Substitute::BORROWED ? (x.from + " is read instead").c_str() : "the game gets one that is full of zeros");
    if (!x.from.empty()) w = wide(paths.disc + "/" + x.from); return x.made;
}
static void make_parents(const std::wstring& w) { for (size_t i = w.find(L'/'); i != std::wstring::npos; i = w.find(L'/', i + 1)) if (i) CreateDirectoryW(w.substr(0, i).c_str(), nullptr); }
u64 host_path(const std::string& guest, bool to_write, std::wstring& out) {
    Places p; if (!places(guest, p)) return ENOENT_; if (to_write && p.own.empty()) return EROFS_; std::wstring own = wide(p.own), original = wide(p.original);
    if (!p.own.empty() && (to_write || exists(own) || p.original.empty())) out = own; else out = original; if (!to_write) { if (out == original) instead(guest, out); if (game.file) game.file(guest, out); } return OK;
}
// Deletes what lies in this folder of the hard disk and on the disc too, and PARAM.SFO as the last one: if the program ends in between, the folder still counts as there and broken, and the next start goes on. Files that the game made itself stay. True: the folder counts as new now.
// Nothing is touched if the folder is a link to another place, or if it cannot be looked through to its end
bool delete_copies(const std::string& dir, const std::string& why) {
    const std::string disc = "/dev_bdvd/PS3_GAME/"; std::wstring w, own; if (host_path(dir + "/PARAM.SFO", true, own)) return false; const std::filesystem::path root = std::filesystem::path(own).parent_path(); std::vector<std::filesystem::path> old; std::error_code e; WIN32_FILE_ATTRIBUTE_DATA a; if (const DWORD x = GetFileAttributesW(root.c_str()); x == INVALID_FILE_ATTRIBUTES || x & FILE_ATTRIBUTE_REPARSE_POINT) return false;
    for (auto i = std::filesystem::recursive_directory_iterator(root, e); !e && i != std::filesystem::recursive_directory_iterator(); i.increment(e)) if (std::error_code f; i->is_regular_file(f)) { const auto u = i->path().lexically_relative(root).generic_u8string(); const std::string rel((const char*)u.data(), u.size()); if (rel != "PARAM.SFO" && !host_path(disc + rel, false, w) && (instead(disc + rel, w) || attributes(w, a))) old.push_back(i->path()); }
    if (e) { log("%s: %s cannot be looked through, nothing is deleted", why.c_str(), dir.c_str()); return false; }
    if (exists(own)) old.push_back(own); u32 gone = 0; for (auto& p : old) { if (p == old.back() && gone + 1 < old.size()) break; gone += DeleteFileW(p.c_str()) != 0; } log("%s: %u of %zu copied files in %s are deleted, the game copies them again", why.c_str(), gone, old.size(), dir.c_str()); return !exists(own);
}
// Does the folder lie in the player's own place, and nowhere else too (an update beside the disc, what the other copy of split-screen has installed)?
bool only_copies(const std::string& dir) { Places p; return places(dir + "/PARAM.SFO", p) && !p.own.empty() && exists(wide(p.own)) && (p.original.empty() || !exists(wide(p.original))); }
// What a game has copied from the disc to the hard disk, from a copy that lacked files, and now the copy is another one (or the other way round). The game compares the two at its start and calls its data broken; on the console the player deletes them then. Asked before the game looks:
// if a file with a stand-in is not the one that the disc gives now (size and first 32 KB), the copies are deleted and the game makes them again
void forget_old_copies(const std::string& dir) {
    const std::string disc = "/dev_bdvd/PS3_GAME/"; std::wstring w; struct Head { u64 bytes = 0; std::vector<u8> b; bool operator==(const Head&) const = default; };
    auto head = [&](const std::string& guest, Head& o) { if (host_path(guest, false, w)) return false; if (const auto* x = instead(guest, w)) { o.bytes = x->bytes; o.b.assign((size_t)std::min<u64>(o.bytes, 32768), 0); return true; }
        WIN32_FILE_ATTRIBUTE_DATA a; if (!attributes(w, a) || a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false; o.bytes = (u64)a.nFileSizeHigh << 32 | a.nFileSizeLow; HANDLE h = CreateFileW((exists(w) ? w : piece(w, 0)).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
        o.b.resize((size_t)std::min<u64>(o.bytes, 32768)); DWORD n = 0; const bool ok = ReadFile(h, o.b.data(), (DWORD)o.b.size(), &n, nullptr) && n == o.b.size(); CloseHandle(h); return ok; };
    std::string other; for (auto& x : game_file().stand_ins) if (x.path.starts_with("PS3_GAME/")) { const std::string rel = x.path.substr(9); Head here, there; if (head(dir + "/" + rel, here) && head(disc + rel, there) && !(here == there)) { other = rel; break; } }
    if (!other.empty()) delete_copies(dir, other + " on the hard disk is not the file of this copy of the disc");
}
static u64 from_windows(DWORD e) {
    switch (e) {
    case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: case ERROR_INVALID_NAME: return ENOENT_; case ERROR_ALREADY_EXISTS: case ERROR_FILE_EXISTS: return EEXIST_; case ERROR_DIR_NOT_EMPTY: return ENOTEMPTY_;
    case ERROR_ACCESS_DENIED: case ERROR_SHARING_VIOLATION: return EACCES_; case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: return ENOSPC_; case ERROR_DIRECTORY: return ENOTDIR_; case ERROR_NOACCESS: return EFAULT_; } return EIO_;
}

// ---- open files
struct Entry { std::string name; WIN32_FILE_ATTRIBUTE_DATA a; };
// Known damage of copies of the disc. A bad place on the disc costs 16 bytes, and one is enough for a level that never finishes loading: the game's zlib gives up, and the game waits for ever. `right` was found out and proven:
// what the bytes unpack to is also elsewhere in the same file, the checksum of the packed block is right again, and zlib packs it to exactly the bytes the block has everywhere else. Only what is damaged in exactly this way is mended.
// The game has the list (GameFunctions::damage)
struct File { SRWLOCK lock = SRWLOCK_INIT; HANDLE h = INVALID_HANDLE_VALUE; u64 at = 0; bool append = false, disc = false, folder = false, write = false; std::vector<Entry> list; size_t next = 0; std::string path; const Damage* damage = nullptr; const std::vector<Piece>* pieces = nullptr; const GameFile::StandIn* made = nullptr; struct More { HANDLE h; u64 from; }; std::vector<More> more; File() = default; File(const File&) = delete; ~File() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); for (auto& x : more) CloseHandle(x.h); } };   // closed when the last transfer has ended. more: the further pieces of a cut file, and where each begins
static SRWLOCK files_lock = SRWLOCK_INIT; static std::map<u32, std::shared_ptr<File>> files;
static std::shared_ptr<File> find(u32 fd) { AcquireSRWLockShared(&files_lock); auto i = files.find(fd); auto f = i == files.end() ? nullptr : i->second; ReleaseSRWLockShared(&files_lock); return f; }
static u32 add(std::shared_ptr<File> f) { AcquireSRWLockExclusive(&files_lock); u32 fd = 3; while (files.count(fd)) fd++; files[fd] = std::move(f); ReleaseSRWLockExclusive(&files_lock); return fd; }
static u64 file_size(HANDLE h) { LARGE_INTEGER n{}; GetFileSizeEx(h, &n); return (u64)n.QuadPart; }
static u64 file_size(const File& f) { return f.made ? f.made->bytes : f.more.empty() ? file_size(f.h) : f.more.back().from + file_size(f.more.back().h); }
static u64 transfer(File& f, bool write, u8* data, u64 size, u64 at, u64& done);
static u64 open_file(const std::string& name, u32 flags, u32& fd) {
    bool write = flags & 3, create = flags & 0100, only_new = flags & 0200, cut = flags & 01000; std::wstring w; Places p; if (!places(name, p)) { log("open %s: no such place", name.c_str()); return ENOENT_; }
    if (write || create) {
        if (p.own.empty()) return EROFS_; w = wide(p.own); std::wstring o = wide(p.original); bool have = exists(w), there = have || (!p.original.empty() && exists(o)); if (!there && !create) return ENOENT_; if (there && create && only_new) return EEXIST_;
        make_parents(w); if (!have && there && !cut && !CopyFileW(o.c_str(), w.c_str(), TRUE)) return from_windows(GetLastError());  // changing an original: work on a copy
    } else if (u64 r = host_path(name, false, w)) return r;
    DWORD a = GetFileAttributesW(w.c_str()); if (a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY) return EISDIR_;
    const GameFile::StandIn* made = write || create ? nullptr : instead(name, w);      // another file that is read instead: host_path has put it into w already
    HANDLE h = made ? INVALID_HANDLE_VALUE : CreateFileW(w.c_str(), write ? (flags & 3) == 1 ? GENERIC_WRITE : GENERIC_READ | GENERIC_WRITE : GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, cut && write ? CREATE_ALWAYS : create ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    std::vector<File::More> more; if (h == INVALID_HANDLE_VALUE && !made && !write && !create && GetLastError() == ERROR_FILE_NOT_FOUND) { auto part = [&](u32 k) { return CreateFileW(piece(w, k).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr); };
        h = part(0); if (h != INVALID_HANDLE_VALUE) { u64 from = file_size(h); for (HANDLE x; (x = part((u32)more.size() + 1)) != INVALID_HANDLE_VALUE; from += file_size(x)) more.push_back({ x, from }); log("%s lies there in %zu pieces", name.c_str(), more.size() + 1); } else SetLastError(ERROR_FILE_NOT_FOUND); }
    if (h == INVALID_HANDLE_VALUE && !made) { DWORD e = GetLastError(); static std::set<std::string> told; static SRWLOCK l = SRWLOCK_INIT; AcquireSRWLockExclusive(&l); if (told.insert(name).second) log("open %s: not there (%lu)", name.c_str(), e); ReleaseSRWLockExclusive(&l); return from_windows(e); }
    auto f = std::make_shared<File>(); f->h = h; f->made = made; f->more = std::move(more); f->append = flags & 02000; f->write = write; f->disc = p.own.empty(); f->path = name;
    if (!write) for (auto& d : std::span(game.damage, game.damage_count)) if (name == d.file) { u8 b[16]; u64 n; if (transfer(*f, false, b, 16, d.at, n) == OK && n == 16 && !memcmp(b, d.wrong, 16)) { f->damage = &d; log("%s: 16 bytes at %llX are damaged in this copy of the disc, the right ones are known and used", name.c_str(), d.at); } }
    if (!write && game.pieces) f->pieces = game.pieces(name);
    fd = add(f); if (!write) tape_file(name.c_str()); log("open %s as %u%s", name.c_str(), fd, write ? " for writing" : ""); return OK;
}
// TMX_PIECES_LOG=1, for tests: what the game does with a file that has places of the port (GameFunctions::pieces): reads of such a place or behind the end, places it goes to, questions for the size
static bool tell_pieces(const File& f) { static const bool on = getenv("TMX_PIECES_LOG") != nullptr; return on && f.pieces; }
static u64 transfer(File& f, bool write, u8* data, u64 size, u64 at, u64& done) {
    done = 0; if (f.made) { if (at < f.made->bytes) memset(data, 0, done = std::min(size, f.made->bytes - at)); return OK; }
    while (done < size) {
        OVERLAPPED o{}; u64 x = at + done, y = x, most = 64 << 20; HANDLE h = f.h; for (auto& p : f.more) { if (x < p.from) { most = std::min(most, p.from - x); break; } h = p.h; y = x - p.from; } o.Offset = (DWORD)y; o.OffsetHigh = (DWORD)(y >> 32); DWORD n = 0, k = (DWORD)std::min<u64>(size - done, most);
        if (!(write ? WriteFile(h, data + done, k, &n, &o) : ReadFile(h, data + done, k, &n, &o))) { DWORD e = GetLastError(); if (e == ERROR_HANDLE_EOF) break; log("%s %s at %llX, %llX bytes to %X: Windows error %lu", write ? "write" : "read", f.path.c_str(), x, size, (u32)(data - g), e); return from_windows(e); }
        done += n; if (n < k) break; }
    if (f.damage && !write) for (u64 x = std::max(at, f.damage->at); x < std::min(at + done, f.damage->at + 16); x++) data[x - at] = f.damage->right[x - f.damage->at];
    if (f.pieces && !write) for (bool more = true; more;) {               // round again when a piece has made the read longer: the next one may begin where that one ends
        more = false; for (auto& p : *f.pieces) { const u64 from = std::max(at, p.at), to = std::min(at + size, p.at + p.bytes.size()); if (from >= to || from > at + done) continue; memcpy(data + (from - at), p.bytes.data() + (from - p.at), to - from); if (to - at > done) done = to - at, more = true; } }
    if (tell_pieces(f)) if (const u64 end = file_size(f); at + size > end || std::any_of(f.pieces->begin(), f.pieces->end(), [&](const Piece& p) { return p.at < at + size && at < p.at + p.bytes.size(); })) log("pieces: read %llX bytes at %llX, got %llX (the file ends at %llX)", size, at, done, end);
    return OK;
}
// TMX_SLOW_READ=MS or MS@SECONDS, for tests: each read of the disc takes so much longer, like on a slow drive, from that second on. Shows what a game does while its world is not loaded yet
static u64 file_move(u32 fd, bool write, u32 at, u64 size, u32 out) {
    static const std::pair<DWORD, u64> slow = [] { unsigned ms = 0; double from = 0; if (const char* e = getenv("TMX_SLOW_READ")) sscanf(e, "%u@%lf", &ms, &from); return std::pair{ (DWORD)ms, micros() + (u64)(from * 1e6) }; }(); if (slow.first && !write && micros() >= slow.second) Sleep(slow.first);
    auto f = find(fd); if (!f || f->folder) return EBADF_; if (write && !f->write) return EBADF_; AcquireSRWLockExclusive(&f->lock); if (write && f->append) f->at = file_size(f->h); u64 n, r = transfer(*f, write, g + at, size, f->at, n); f->at += n; ReleaseSRWLockExclusive(&f->lock); if (out) st64(g + out, n); return r;
}
static u64 file_close(u32 fd, bool folder) { std::shared_ptr<File> f; AcquireSRWLockExclusive(&files_lock); auto i = files.find(fd); bool ok = i != files.end() && i->second->folder == folder; if (ok) { f = i->second; files.erase(i); } ReleaseSRWLockExclusive(&files_lock); return ok ? OK : EBADF_; }
static u64 file_seek(u32 fd, s64 by, u32 from, u32 out) { auto f = find(fd); if (!f || f->folder) return EBADF_; if (from > 2) return EINVAL_; AcquireSRWLockExclusive(&f->lock); s64 x = by + (from == 1 ? (s64)f->at : from == 2 ? (s64)file_size(*f) : 0); if (tell_pieces(*f) && x > (s64)file_size(*f)) log("pieces: goes to %llX, behind the end", x); if (x >= 0) { f->at = (u64)x; if (out) st64(g + out, f->at); } ReleaseSRWLockExclusive(&f->lock); return x < 0 ? EINVAL_ : OK; }

// ---- { mode, user, group, three times, size, block size }, 52 bytes without gaps
static void put_stat(u32 at, const WIN32_FILE_ATTRIBUTE_DATA& a, bool disc) {
    bool d = a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY; auto time = [](FILETIME f) { return (((u64)f.dwHighDateTime << 32 | f.dwLowDateTime) - 116444736000000000ull) / 10000000; };
    st32(g + at, (d ? 0040000 : 0100000) | (disc ? 0555 : d ? 0777 : 0666)); st32(g + at + 4, 0); st32(g + at + 8, 0); st64(g + at + 12, time(a.ftLastAccessTime)); st64(g + at + 20, time(a.ftLastWriteTime)); st64(g + at + 28, time(a.ftLastWriteTime)); st64(g + at + 36, d ? 0 : (u64)a.nFileSizeHigh << 32 | a.nFileSizeLow); st64(g + at + 44, disc ? 2048 : 4096);
}
static WIN32_FILE_ATTRIBUTE_DATA of_made(const GameFile::StandIn& x) { WIN32_FILE_ATTRIBUTE_DATA a{}; if (!GetFileAttributesExW(wide(paths.disc).c_str(), GetFileExInfoStandard, &a)) a = {}; a.dwFileAttributes = FILE_ATTRIBUTE_READONLY; a.nFileSizeHigh = (DWORD)(x.bytes >> 32); a.nFileSizeLow = (DWORD)x.bytes; return a; }      // as old as the copy of the disc
static u64 stat_path(const std::string& name, u32 at) { std::wstring w; if (u64 r = host_path(name, false, w)) return r; WIN32_FILE_ATTRIBUTE_DATA a; if (const auto* x = instead(name, w)) a = of_made(*x); else if (!attributes(w, a)) return from_windows(GetLastError()); std::string s; clean(name, s); put_stat(at, a, starts(s, "/dev_bdvd")); return OK; }
static u64 stat_file(u32 fd, u32 at) { auto f = find(fd); if (!f) return EBADF_; if (f->folder) return stat_path(f->path, at); if (f->made) { put_stat(at, of_made(*f->made), true); return OK; } BY_HANDLE_FILE_INFORMATION i; if (!GetFileInformationByHandle(f->h, &i)) return from_windows(GetLastError()); WIN32_FILE_ATTRIBUTE_DATA a{ i.dwFileAttributes, i.ftCreationTime, i.ftLastAccessTime, i.ftLastWriteTime, i.nFileSizeHigh, i.nFileSizeLow }; if (u64 n = f->more.empty() ? 0 : file_size(*f)) { a.nFileSizeHigh = (DWORD)(n >> 32); a.nFileSizeLow = (DWORD)n; } if (tell_pieces(*f)) log("pieces: asks for the size"); put_stat(at, a, f->disc); return OK; }

// ---- folders: what the game wrote and the originals together
static u64 open_folder(const std::string& name, u32& fd) {
    Places p; if (!places(name, p)) return ENOENT_; auto f = std::make_shared<File>(); f->folder = true; f->path = name; f->disc = p.own.empty(); std::set<std::string> seen; bool any = false;
    for (auto& dir : { p.own, p.original }) if (!dir.empty()) {
        DWORD a = GetFileAttributesW(wide(dir).c_str()); if (a == INVALID_FILE_ATTRIBUTES) continue; if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return ENOTDIR_; any = true;
        WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((wide(dir) + L"/*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) continue;
        do { std::string n = narrow(d.cFileName), k = n; for (char& x : k) x = (char)tolower((u8)x); if (n.size() < 256 && seen.insert(k).second) f->list.push_back({ n, { d.dwFileAttributes, d.ftCreationTime, d.ftLastAccessTime, d.ftLastWriteTime, d.nFileSizeHigh, d.nFileSizeLow } }); } while (FindNextFileW(h, &d)); FindClose(h); }
    for (size_t i = 0; i < f->list.size(); i++) if (std::string n = f->list[i].name; n.ends_with(".66600") && !(f->list[i].a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {      // the pieces of a cut file are shown as that file
        n.resize(n.size() - 6); std::string low = n; for (char& x : low) x = (char)tolower((u8)x); if (!seen.insert(low).second) continue; std::wstring w; WIN32_FILE_ATTRIBUTE_DATA a; if (host_path(name + "/" + n, false, w) || !attributes(w, a)) continue; f->list[i] = { n, a };
        for (u32 k = 1;; k++) { auto x = std::find_if(f->list.begin(), f->list.end(), [&](const Entry& e) { return !_stricmp(e.name.c_str(), (n + "." + std::to_string(66600 + k)).c_str()); }); if (x == f->list.end()) break; if ((size_t)(x - f->list.begin()) < i) i--; f->list.erase(x); } }
    if (!any) return ENOENT_; fd = add(f); return OK;
}
static void put_name(u32 at, const Entry& e) { g[at] = e.a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? 1 : 2; g[at + 1] = (u8)e.name.size(); memset(g + at + 2, 0, 256); memcpy(g + at + 2, e.name.data(), e.name.size()); }
static u64 read_folder(u32 fd, u32 at, u32 out) { auto f = find(fd); if (!f || !f->folder) return EBADF_; AcquireSRWLockExclusive(&f->lock); bool more = f->next < f->list.size(); if (more) put_name(at, f->list[f->next++]); ReleaseSRWLockExclusive(&f->lock); st64(g + out, more ? 258 : 0); return OK; }

static u64 make_folder(const std::string& name) { std::wstring w, o; if (u64 r = host_path(name, true, w)) return r; host_path(name, false, o); if (exists(o)) return EEXIST_; size_t s = name.find_last_of('/', name.find_last_not_of('/')); std::wstring up; if (s && (host_path(name.substr(0, s), false, up) || !exists(up)) && std::count(name.begin(), name.end(), '/') > 2) return ENOENT_; make_parents(w); return CreateDirectoryW(w.c_str(), nullptr) ? OK : from_windows(GetLastError()); }
static u64 remove_path(const std::string& name, bool folder) { std::wstring w; if (u64 r = host_path(name, true, w)) return r; if (!exists(w)) { std::wstring o; host_path(name, false, o); if (!exists(o)) return ENOENT_; log("the game wants to delete %s, which is one of the originals: refused", name.c_str()); return EACCES_; } return (folder ? RemoveDirectoryW(w.c_str()) : DeleteFileW(w.c_str())) ? OK : from_windows(GetLastError()); }
static u64 set_size(HANDLE h, u64 n) { FILE_END_OF_FILE_INFO i; i.EndOfFile.QuadPart = (LONGLONG)n; return SetFileInformationByHandle(h, FileEndOfFileInfo, &i, sizeof i) ? OK : from_windows(GetLastError()); }
static u64 cut_file(u32 fd, u64 n) { auto f = find(fd); if (!f || !f->write) return EBADF_; return set_size(f->h, n); }

#define NAME string_at(A(0))
#define BOTH(number, name, library) static u64 do_##name(Ppu& c, u8* m); SYS(number, name) { return do_##name(c, m); } LIB(library) { return do_##name(c, m); } static u64 do_##name([[maybe_unused]] Ppu& c, [[maybe_unused]] u8* m)
BOTH(802, fs_read, cellFsRead) { return file_move(A(0), false, A(1), A64(2), A(3)); }
BOTH(803, fs_write, cellFsWrite) { return file_move(A(0), true, A(1), A64(2), A(3)); }
BOTH(804, fs_close, cellFsClose) { return file_close(A(0), false); }
BOTH(805, fs_opendir, cellFsOpendir) { u32 fd; u64 r = open_folder(NAME, fd); if (!r) st32(m + A(1), fd); return r; }
BOTH(806, fs_readdir, cellFsReaddir) { return read_folder(A(0), A(1), A(2)); }
BOTH(807, fs_closedir, cellFsClosedir) { return file_close(A(0), true); }
BOTH(808, fs_stat, cellFsStat) { return stat_path(NAME, A(1)); }
BOTH(809, fs_fstat, cellFsFstat) { return stat_file(A(0), A(1)); }
BOTH(811, fs_mkdir, cellFsMkdir) { return make_folder(NAME); }
BOTH(812, fs_rename, cellFsRename) { std::wstring a, b, o; if (u64 r = host_path(NAME, true, a)) return r; if (u64 r = host_path(string_at(A(1)), true, b)) return r; host_path(string_at(A(1)), false, o); if (exists(o)) return EEXIST_; make_parents(b); return MoveFileExW(a.c_str(), b.c_str(), 0) ? OK : from_windows(GetLastError()); }
BOTH(813, fs_rmdir, cellFsRmdir) { return remove_path(NAME, true); }
BOTH(814, fs_unlink, cellFsUnlink) { return remove_path(NAME, false); }
BOTH(818, fs_lseek, cellFsLseek) { return file_seek(A(0), (s64)A64(1), A(2), A(3)); }
BOTH(820, fs_fsync, cellFsFsync) { auto f = find(A(0)); if (!f) return EBADF_; if (f->write) FlushFileBuffers(f->h); return OK; }
BOTH(831, fs_truncate, cellFsTruncate) { u32 fd; if (u64 r = open_file(NAME, 2, fd)) return r; u64 r = cut_file(fd, A64(1)); file_close(fd, false); return r; }
BOTH(832, fs_ftruncate, cellFsFtruncate) { return cut_file(A(0), A64(1)); }
BOTH(834, fs_chmod, cellFsChmod) { std::wstring w; if (u64 r = host_path(NAME, false, w)) return r; return exists(w) ? OK : ENOENT_; }  // rights are not kept
// Encrypted game files: some are plain already in the player's copy, the others were decrypted beforehand (game.txt, [data]; made with RPCS3 from the player's own file)
static std::string plain_of(const std::string& n) {                    // where the decrypted one lies; one that game.txt does not know: where it would be
    std::string s; const bool disc = starts(n, "/dev_bdvd"); if (clean(n, s)) for (auto& d : game_file().data) if (starts(s, (d.place_of == "disc" ? "/dev_bdvd/" : game_folder() + "/") + d.from)) return d.file; return "exe/sdat/" + std::string(disc ? "disc" : "update") + n.substr(n.find_last_of('/')) + ".unedat";
}
bool unlocked(const std::string& n, std::wstring& w) {                 // bought DLC that the player's licence has unlocked (brought.cpp)
    std::string s; if (!clean(n, s) || !starts(s, "/dev_hdd0/game")) return false; w = wide(paths.user + "/unlocked" + s.substr(9)); return exists(w);
}
static u32 open_plain(const std::string& n) {                          // the decrypted copy of an encrypted file, as a new open file
    const std::string plain = plain_of(n); std::wstring w; if (!unlocked(n, w)) w = wide(plain); HANDLE h = CreateFileW(w.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) stop("%s is encrypted and %s is missing", n.c_str(), plain.c_str()); auto f = std::make_shared<File>(); f->h = h; f->disc = true; f->path = n; return add(f);
}
u32 open_decrypted(u32 fd) { auto f = find(fd); if (!f) stop("no such open file: %u", fd); return open_plain(f->path); }
// The fourth argument says that the file is protected: { 2 (64 bits) }, 8 bytes, for one that was bought (the values: RPCS3). It is then read as if it were not; only what is unlocked can be
BOTH(801, fs_open, cellFsOpen) {
    const std::string n = NAME; u32 fd = 0; u64 r = open_file(n, A(1), fd); std::wstring w; char head[4]{}; u64 k; if (!r && !(A(1) & 3) && A(3) && A64(4) == 8 && ld64(m + A(3)) == 2 && unlocked(n, w)) if (auto f = find(fd); !transfer(*f, false, (u8*)head, 4, 0, k) && !memcmp(head, "NPD", 4)) { file_close(fd, false); fd = open_plain(n); log("open %s: the unlocked one, as %u", n.c_str(), fd); }
    st32(m + A(2), r ? ~0u : fd); return r;
}
LIB(cellFsSdataOpen) {
    std::string n = NAME; u32 fd = 0; u64 r = open_file(n, 0, fd); if (r) { st32(m + A(2), ~0u); return r; } char head[4]{}; u64 k; { auto f = find(fd); r = transfer(*f, false, (u8*)head, 4, 0, k); }
    if (!r && !memcmp(head, "NPD", 4)) { file_close(fd, false); fd = open_plain(n); }
    st32(m + A(2), fd); return r;
}
LIB(cellFsSdataOpenByFd) {  // (open file, flags, new file*, where it begins in there (64 bits), -, -). The game closes its own file itself, so that one stays open, and where it stands does not change
    const u32 out = A(2); const u64 from = A64(3); if (!out) return EFAULT_; st32(m + out, ~0u); auto f = find(A(0)); if (!f || f->folder) return EBADF_; if (from) stop("%s: an encrypted file inside an archive, at %llX, is not written", f->path.c_str(), from);
    char head[4]{}; u64 k; if (u64 r = transfer(*f, false, (u8*)head, 4, 0, k)) return r; u32 fd = 0; if (!memcmp(head, "NPD", 4)) fd = open_plain(f->path); else if (u64 r = open_file(f->path, 0, fd)) return r; st32(m + out, fd); return OK;      // not encrypted in this copy: the file as it is
}
BOTH(815, fs_utime, cellFsUtime) {  // (path, { last access, last change } in seconds since 1970)
    std::wstring w; if (u64 r = host_path(NAME, true, w)) return r; if (!exists(w)) { host_path(NAME, false, w); return exists(w) ? EACCES_ : ENOENT_; } auto time = [&](u32 at) { u64 t = ld64(m + at) * 10000000 + 116444736000000000ull; return FILETIME{ (DWORD)t, (DWORD)(t >> 32) }; }; FILETIME a = time(A(1)), b = time(A(1) + 8);
    HANDLE h = CreateFileW(w.c_str(), FILE_WRITE_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); if (h == INVALID_HANDLE_VALUE) return from_windows(GetLastError()); bool ok = SetFileTime(h, nullptr, &a, &b); DWORD e = GetLastError(); CloseHandle(h); return ok ? OK : from_windows(e);
}
LIB(cellFsReadWithOffset) { auto f = find(A(0)); if (!f || f->folder) return EBADF_; u64 n, r = transfer(*f, false, g + A(2), A64(3), A64(1), n); if (A(4)) st64(m + A(4), n); return r; }
LIB(cellFsWriteWithOffset) { auto f = find(A(0)); if (!f || !f->write) return EBADF_; u64 n, r = transfer(*f, true, g + A(2), A64(3), A64(1), n); if (A(4)) st64(m + A(4), n); return r; }
LIB(cellFsFGetBlockSize) { auto f = find(A(0)); if (!f) return EBADF_; st64(m + A(1), f->disc ? 2048 : 512); st64(m + A(2), f->disc ? 2048 : 4096); return OK; }
LIB(cellFsGetBlockSize) {  // (path, bytes of a sector*, bytes of a block*): 2048 on the disc, 512 and 4096 on the console's hard disk (from memory)
    const std::string n = NAME; std::wstring w; if (u64 r = host_path(n, false, w)) return r; if (!exists(w) && !instead(n, w)) return ENOENT_; const bool disc = n.starts_with("/dev_bdvd"); st64(m + A(1), disc ? 2048 : 512); st64(m + A(2), disc ? 2048 : 4096); return OK;
}
LIB(cellFsGetFreeSize) { ULARGE_INTEGER n{}; CreateDirectoryW(wide(paths.user).c_str(), nullptr); GetDiskFreeSpaceExW(wide(paths.user).c_str(), &n, nullptr, nullptr); u64 k = std::min<u64>(n.QuadPart, 100ull << 30); st32(m + A(1), 4096); st64(m + A(2), k / 4096); return OK; }  // at most 100 GB, a size the console could have
LIB(cellFsGetDirectoryEntries) {
    auto f = find(A(0)); if (!f || !f->folder) return EBADF_; u32 n = 0; AcquireSRWLockExclusive(&f->lock); for (; (n + 1) * 312 <= A(2) && f->next < f->list.size(); n++) { const Entry& e = f->list[f->next++]; put_stat(A(1) + n * 312, e.a, f->disc); put_name(A(1) + n * 312 + 52, e); } ReleaseSRWLockExclusive(&f->lock); st32(m + A(3), n); return OK;
}

// ---- reading and writing in the background: one worker, which also calls the game back { file, offset, address, size, the game's own }
struct Job { u32 aio, id, callback; bool write; }; static SRWLOCK jobs_lock = SRWLOCK_INIT; static CONDITION_VARIABLE jobs_there = CONDITION_VARIABLE_INIT; static std::deque<Job> jobs; static u32 job_ids; static bool worker;
static void run_jobs(Thread& t) {
    for (;;) {
        AcquireSRWLockExclusive(&jobs_lock); t.doing = "file work"; while (jobs.empty()) SleepConditionVariableSRW(&jobs_there, &jobs_lock, INFINITE, 0); t.doing = nullptr; Job j = jobs.front(); jobs.pop_front(); ReleaseSRWLockExclusive(&jobs_lock);
        auto f = find((u32)ld32(g + j.aio)); u64 n = 0, r = EBADF_; if (f && !f->folder && (!j.write || f->write)) r = transfer(*f, j.write, g + (u32)ld32(g + j.aio + 16), ld64(g + j.aio + 24), ld64(g + j.aio + 8), n); guest_call(t.cpu, j.callback, { j.aio, r, j.id, n });
    }
}
LIB(cellFsAioInit) { AcquireSRWLockExclusive(&jobs_lock); bool start = !worker; worker = true; ReleaseSRWLockExclusive(&jobs_lock); if (start) { Thread* t = thread_create("file worker", 0, 0, 1000, 0x10000, false, run_jobs); if (!t) return ENOMEM_; thread_start(t); } return OK; }
LIB(cellFsAioFinish) { return OK; }
static u64 add_job(Ppu& c, u8* m, bool write) { if (!worker) return EINVAL_; AcquireSRWLockExclusive(&jobs_lock); u32 id = ++job_ids; st32(m + A(1), id); jobs.push_back({ A(0), id, A(2), write }); ReleaseSRWLockExclusive(&jobs_lock); WakeConditionVariable(&jobs_there); return OK; }
LIB(cellFsAioRead) { return add_job(c, m, false); }
LIB(cellFsAioWrite) { return add_job(c, m, true); }
LIB(cellFsAioCancel) { Job j{}; bool got = false; AcquireSRWLockExclusive(&jobs_lock); for (auto i = jobs.begin(); i != jobs.end(); ++i) if (i->id == A(0)) { j = *i; jobs.erase(i); got = true; break; } ReleaseSRWLockExclusive(&jobs_lock); if (!got) return EINVAL_; guest_call(c, j.callback, { j.aio, ECANCELED_, j.id, 0 }); return OK; }
}
