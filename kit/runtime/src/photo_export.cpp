// cellPhotoExport: the game gives a picture to the console's photo album. Here it becomes a file of its own in the folder `photos`, beside the player's saved games (rt.h, Paths::saves), or in the user folder without one.
// The three calls answer at once and tell the result later, on the thread of cellSysutilCheckCallback: function(result, the game's own value). The order of the arguments was read in a game that uses them; the numbers of the errors are from memory of RPCS3's cellPhotoExport.cpp.
#include "rt.h"
#include "dialogs.h"
#include <filesystem>
namespace tmx::rt {
namespace fs = std::filesystem;
constexpr u64 PHOTO_BUSY = 0xFFFFFFFF8002C201ull, PHOTO_PARAM = 0xFFFFFFFF8002C203ull, PHOTO_ACCESS = 0xFFFFFFFF8002C204ull, PHOTO_NOT_INIT = 0xFFFFFFFF8002C20Aull;
enum : u32 { ALBUM_CLOSED, ALBUM_OPEN, ALBUM_BUSY };                   // busy: a result is still to be told
static SRWLOCK album_lock = SRWLOCK_INIT; static u32 album;
struct AlbumLock { AlbumLock() { AcquireSRWLockExclusive(&album_lock); } ~AlbumLock() { ReleaseSRWLockExclusive(&album_lock); } };
static u64 tell_later(u32 f, u32 user, u64 result, u32 then) {
    album = ALBUM_BUSY; at_check_callback([=](Ppu& c) { { AlbumLock l; album = then; } guest_call(c, f, { result, user }); }); return OK;      // open again before the game hears of it: it may ask for the next one in its function
}
static fs::path of_utf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string file_name(const std::string& title) {                // a name that Windows takes, out of whatever the game calls the picture
    std::string s; for (char c : title) if (s.size() < 60) s += (u8)c < 32 || strchr("<>:\"/\\|?*", c) ? '_' : c;
    while (!s.empty() && ((u8)s.back() & 0xC0) == 0x80 && s.size() >= 60) s.pop_back(); if (s.size() >= 60 && (u8)s.back() >= 0xC0) s.pop_back();      // no half letter at the end
    while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back(); return "Photo" + (s.empty() ? s : " " + s);      // the word in front: CON and its like are no names for a file
}
static const char* kind_of(const fs::path& p) {                         // by what is in it: the game may call it anything
    u8 b[4] = {}; HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return nullptr; DWORD n = 0; ReadFile(h, b, 4, &n, nullptr); CloseHandle(h);
    return n < 4 ? nullptr : !memcmp(b, "\x89PNG", 4) ? ".png" : b[0] == 0xFF && b[1] == 0xD8 ? ".jpg" : !memcmp(b, "GIF8", 4) ? ".gif" : b[0] == 'B' && b[1] == 'M' ? ".bmp" : nullptr;
}
static u64 into_album(const std::string& from, const std::string& title) {
    std::wstring w; if (host_path(from, false, w)) return PHOTO_ACCESS; const char* kind = kind_of(w); if (!kind) { log("photo: %s is not there or is no picture", from.c_str()); return PHOTO_ACCESS; }
    const fs::path dir = of_utf8(paths.saves.empty() ? paths.user : paths.saves) / "photos"; std::error_code e; fs::create_directories(dir, e); const std::string name = file_name(title);
    for (u32 k = 1; k < 100000; k++) {                                  // never over an older one
        const fs::path to = dir / of_utf8(k == 1 ? name + kind : name + " (" + std::to_string(k) + ")" + kind);
        if (CopyFileW(w.c_str(), to.c_str(), TRUE)) { SetFileAttributesW(to.c_str(), FILE_ATTRIBUTE_NORMAL); const auto u = to.u8string(); log("photo: written to %s", std::string(u.begin(), u.end()).c_str()); return OK; }
        if (GetLastError() != ERROR_FILE_EXISTS) { log("photo: cannot be written, Windows says %lu", GetLastError()); return PHOTO_ACCESS; }
    }
    return PHOTO_ACCESS;
}
LIB(cellPhotoExportInitialize) { if (A(0) || !A(2)) return PHOTO_PARAM; AlbumLock l; if (album) return PHOTO_BUSY; return tell_later(A(2), A(3), OK, ALBUM_OPEN); }      // (version 0, memory container, function, the game's own)
LIB(cellPhotoExportFromFile) {  // (folder*, file*, { title*, title of the game*, comment*, 0 }, function, the game's own)
    if (!A(0) || !A(1) || !A(2) || !A(3)) return PHOTO_PARAM; AlbumLock l; if (!album) return PHOTO_NOT_INIT; if (album == ALBUM_BUSY) return PHOTO_BUSY;
    const u32 t = (u32)ld32(m + A(2)); return tell_later(A(3), A(4), into_album(string_at(A(0), 1024) + "/" + string_at(A(1), 256), t ? string_at(t, 256) : ""), ALBUM_OPEN);
}
LIB(cellPhotoExportFinalize) { if (!A(0)) return PHOTO_PARAM; AlbumLock l; if (!album) return PHOTO_NOT_INIT; if (album == ALBUM_BUSY) return PHOTO_BUSY; return tell_later(A(0), A(1), OK, ALBUM_CLOSED); }      // (function, the game's own)
}
