// PROGRAM.exe in the folder of a game: starts build\runtime\tmx.exe there, so that a port that was built on this PC opens with a double click. Built by tools/make_exe.py.
// Nothing of the game is in it. It is not the program for players: that one brings the setup along (launcher/src, tools/make_release.ps1).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <string>
#include <vector>
#include "../src/where.h"
#include "launcher_names.h"
#include "start_sets.h"
#include "start_update.h"
static bool is_set(const wchar_t* name) { return GetEnvironmentVariableW(name, nullptr, 0) || GetLastError() != ERROR_ENVVAR_NOT_FOUND; }
static void give(const wchar_t* name, const wchar_t* value) { if (!is_set(name)) SetEnvironmentVariableW(name, value); }      // what somebody has set already stays
static int sorry(const std::wstring& text) { wchar_t title[300] = L""; LoadStringW(GetModuleHandleW(nullptr), 1, title, 300); if (!is_set(L"TMX_NO_BOX")) MessageBoxW(nullptr, text.c_str(), title, MB_OK | MB_ICONERROR); return 1; }
// The log of the start before is not written over: a player tells of a fault when the game may have been started again. It goes to build\run\earlier, named after the time it was written last; the newest 20 stay
static void keep_log(const std::wstring& run) {
    const std::wstring log = run + L"\\log.txt", kept = run + L"\\earlier"; WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(log.c_str(), GetFileExInfoStandard, &a) || !a.nFileSizeLow) return; FILETIME l; SYSTEMTIME t; if (!FileTimeToLocalFileTime(&a.ftLastWriteTime, &l) || !FileTimeToSystemTime(&l, &t)) return;
    wchar_t name[40]; swprintf_s(name, L"\\log_%04u%02u%02u_%02u%02u%02u.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); CreateDirectoryW(kept.c_str(), nullptr); if (!MoveFileExW(log.c_str(), (kept + name).c_str(), MOVEFILE_REPLACE_EXISTING)) return;      // the game still runs and holds it
    std::vector<std::wstring> all; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((kept + L"\\log_????????_??????.txt").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do all.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); std::sort(all.begin(), all.end()); for (size_t i = 0; i + 20 < all.size(); i++) DeleteFileW((kept + L"\\" + all[i]).c_str());
}
// A game with two versions (game_update.txt) has two programs here: build\runtime of the disc alone, build\runtime_update with the update. The second one is taken when it is built and the update is there, in the game already or still in "updates or DLC"
struct File { unsigned long long bytes; const wchar_t* path; }; static const std::vector<File> kUpdate = { UPDATE_FILES };      // start_update.h, from must_have of [update]; empty: no second version
static bool is_update(const std::wstring& folder) { for (auto& f : kUpdate) { WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW((folder + L"\\" + f.path).c_str(), GetFileExInfoStandard, &a) || (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || ((unsigned long long)a.nFileSizeHigh << 32 | a.nFileSizeLow) != f.bytes) return false; } return !kUpdate.empty(); }
static bool has_update(const std::wstring& folder, int deep) {
    if (is_update(folder)) return true; if (!deep) return false; WIN32_FIND_DATAW d; const HANDLE h = FindFirstFileW((folder + L"\\*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return false; bool found = false;
    do if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && d.cFileName[0] != L'.') found = has_update(folder + L"\\" + d.cFileName, deep - 1); while (!found && FindNextFileW(h, &d)); FindClose(h); return found;
}
static bool with_update(const std::wstring& here) {
    if (GetFileAttributesW((here + L"\\build\\runtime_update\\tmx.exe").c_str()) == INVALID_FILE_ATTRIBUTES) return false; wchar_t v[20] = L""; GetEnvironmentVariableW(L"TMX_GAME_VERSION", v, 20); if (!wcscmp(v, L"disc")) return false; if (!wcscmp(v, L"update")) return true;
    wchar_t u[2000] = L""; GetEnvironmentVariableW(L"TMX_UPDATE", u, 2000); return is_update(*u ? std::wstring(u) : here + L"\\game\\update") || has_update(here + L"\\" + tmx::ui::kContent, 4);
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR more, int) {
    std::wstring here(32768, 0); here.resize(GetModuleFileNameW(nullptr, here.data(), (DWORD)here.size())); here.resize(here.find_last_of(L'\\'));      // the folder may be moved as a whole
    const std::wstring where = here + (with_update(here) ? L"\\build\\runtime_update\\" : L"\\build\\runtime\\"), game = where + L"tmx.exe"; if (GetFileAttributesW(game.c_str()) == INVALID_FILE_ATTRIBUTES) return sorry(L"The game was not found:\n\n" + game + L"\n\nThis file has to stay in the folder of the port, and the port has to be built.");
    if (!is_set(L"TMX_USER")) { if (!is_set(L"TMX_SAVES")) if (const std::wstring s = tmx::ui::saves_of(L"" GAME_PROGRAM); !s.empty()) give(L"TMX_SAVES", s.c_str()); give(L"TMX_CONTENT", (here + L"\\" + tmx::ui::kContent).c_str()); }      // saved games in Windows' "Saved Games", updates and DLC beside this file. Whoever names a folder for the user, as tests do, gets everything there and touches no player's saves
    for (auto& x : kStart) if (x[0]) give(x[0], x[1]);      // [start] of game.txt
    give(L"TMX_USER", L"user"); CreateDirectoryW((here + L"\\build\\run").c_str(), nullptr); if (!is_set(L"TMX_LOG")) keep_log(here + L"\\build\\run"); give(L"TMX_LOG", L"build\\run\\log.txt");       // saves and settings; the log, in a folder of its own as with the packed program, because the runtime keeps its tape of the controls beside it (tape.cpp)
    // It runs under the game's own name: graphics drivers keep what they know by the name of the program. Intel's has one store of shaders for each name, and that of tmx.exe, shared by every port on a PC, was full (512 MB) and cost 57 s at each start (seen on 27 December 2026)
    std::wstring own = where + L"" GAME_PROGRAM L".exe"; if (_wcsicmp(own.c_str(), game.c_str())) { DeleteFileW(own.c_str()); if (!CreateHardLinkW(own.c_str(), game.c_str(), nullptr)) own = game; }      // a second name for the same file, made anew each time because a build may have replaced it. In use, or a drive that knows no second names: the old way
    std::wstring line = L"\"" + own + L"\""; if (more && *more) line += L" " + std::wstring(more); STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION p{};
    if (!CreateProcessW(own.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, here.c_str(), &s, &p)) { const DWORD e = GetLastError(); return sorry(L"Windows could not start the game (error " + std::to_wstring(e) + L"):\n\n" + game); }      // tmx.exe is a console program: no black window beside the game
    AllowSetForegroundWindow(p.dwProcessId); DWORD code = 0; if (WaitForSingleObject(p.hProcess, 5000) == WAIT_OBJECT_0) GetExitCodeProcess(p.hProcess, &code); CloseHandle(p.hThread); CloseHandle(p.hProcess); if (!code) return 0;
    wchar_t log[2000] = L""; GetEnvironmentVariableW(L"TMX_LOG", log, 2000); return sorry(L"The game ended at once (code " + std::to_wstring(code) + L"). The reason is at the end of its log:\n\n" + log);      // before it draws, the game itself shows no window with the reason (stop() in core.cpp)
}
