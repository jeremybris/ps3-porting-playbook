// Where an installation keeps its data, and the name under which its game runs. The game (app.cpp) and the Configuration program (config/config.cpp) must mean the same folder and the same name:
// whoever holds the mutex of this name may write settings.ini, nobody else.
#pragma once
#include <cwctype>
#include <filesystem>
#include <format>
#include <string>
#include <shlobj.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
namespace tmx::ui {
// Where the player's saved games and trophies lie: a folder with the game's name in Windows' "Saved Games", which is another one for every user (normally C:\\Users\\NAME\\Saved Games) and may have been moved to another drive, so Windows is asked. If it is not there it is made
inline std::filesystem::path saves_of(const std::wstring& program) {
    PWSTR w = nullptr; std::filesystem::path p; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, KF_FLAG_CREATE, nullptr, &w))) p = w; CoTaskMemFree(w); w = nullptr;
    if (p.empty()) { if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, KF_FLAG_DONT_VERIFY, nullptr, &w))) p = w; CoTaskMemFree(w); }      // it is on a drive that is not there now: the game says so, instead of beginning a second folder
    if (p.empty()) if (const wchar_t* h = _wgetenv(L"USERPROFILE"); h && *h) p = std::filesystem::path(h) / L"Saved Games"; if (p.empty()) return p; p /= program; std::error_code e; std::filesystem::create_directories(p, e); return p;      // empty: Windows does not say it, then they stay in user/
}
// Where the saves of this installation go; empty: into its own data folder (user/dev_hdd0/home/00000001). RecompLauncher backs up, moves and synchronises only what lies in the folder it gave (its docs/DEVELOPERS.md, "Not allowed": writing outside it). kept: "yes" once it has set up or started this installation, so that a start by hand later goes on with the same saves and does not begin a second place
inline std::filesystem::path saves_for(const std::wstring& program, bool in_launcher, const std::string& kept) { return in_launcher || kept == "yes" ? std::filesystem::path() : saves_of(program); }
inline const wchar_t* const kContent = L"updates or DLC";              // the folder beside the program for the player's packages (runtime/src/brought.cpp)
// Where an installation in this folder keeps everything that was made: recompdata, the name that RecompLauncher uses too (player standard 9.5); "data" where an earlier version has made one
inline std::filesystem::path data_in(const std::filesystem::path& home) { std::error_code e; return std::filesystem::exists(home / "data/user/setup.ini", e) ? home / "data" : home / "recompdata"; }
// said: --data or RecompLauncher's variable, an absolute path, else empty. A folder that has "user" beside the program and nothing of the above is one of an older layout or of a test version
inline std::filesystem::path data_of(const std::filesystem::path& home, const std::filesystem::path& said) { std::error_code e; if (!said.empty()) return said; const std::filesystem::path d = data_in(home); return std::filesystem::is_directory(home / "user", e) && !std::filesystem::exists(d, e) ? home : d; }
// The same folder has the same name whichever way it was reached (short names, links, another drive letter). TMX_USER: tests may run beside each other
inline std::wstring installation_name(const std::filesystem::path& data) {
    std::error_code e; std::filesystem::path p = std::filesystem::weakly_canonical(data, e); if (e) p = data; const wchar_t* u = _wgetenv(L"TMX_USER"); const std::wstring n = p.wstring() + L"|" + (u ? u : L""); uint64_t h = 5381; for (wchar_t c : n) h = h * 33 + std::towlower(c == L'/' ? L'\\' : c); return std::format(L"{:016x}", h);
}
inline const std::wstring kGameLock = L"TMX.PCPort.";        // and the name behind it
}
