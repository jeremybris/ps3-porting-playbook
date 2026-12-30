// A second player on this PC, in a second copy of the program: second.h
#include "second.h"
#include "game_file.h"
#include "hdr.h"
#include "input_second.h"
#include "window.h"
#include <algorithm>
#include <mutex>
#include <thread>
namespace tmx::rt { extern void (*program_ends)(int code); }          // core.cpp: set by the launcher
namespace tmx::rt::second {
static bool starts(const std::string& s, const char* with) { return !_strnicmp(s.c_str(), with, strlen(with)); }
Variables variables(const Variables& now, const Variables& start, const Variables& with, const std::string& user, const std::string& log_) {
    static const char* const kept[] = { "TMX_DISC", "TMX_UPDATE", "TMX_CODE", "TMX_SHADERC", "TMX_SHADER_STORE", "TMX_CONTROLLERS", "TMX_GPU", "TMX_HIDDEN_WINDOW", "TMX_HDR_PRETEND" }; Variables r; const auto put = [&](const std::string& n, const std::string& v) { std::erase_if(r, [&](auto& x) { return !_stricmp(x.first.c_str(), n.c_str()); }); r.push_back({ n, v }); };
    for (auto& [n, v] : now) { bool ours = starts(n, "TMX_") || starts(n, "RL_"); for (const char* k : kept) if (!_stricmp(n.c_str(), k)) ours = false; for (auto& s : start) if (!_stricmp(n.c_str(), s.first.c_str())) ours = false; if (!ours) put(n, v); }
    put("TMX_USER", user + "/player2"); put("TMX_INSTALLED", user); put("TMX_LOG", log_); put("TMX_NO_BOX", "1"); put("TMX_FULLSCREEN", "0"); put("TMX_SECOND", input::second_name()); for (auto& [n, v] : with) put(n, v); return r;
}
void part_of(u32 l, bool second, long w, long h, RECT& r) { r = { 0, 0, w, h }; if (l == LEFT_RIGHT) (second ? r.left : r.right) = w / 2; if (l == TOP_BOTTOM) (second ? r.top : r.bottom) = h / 2; }
static input::SecondShared* both() { return input::second_shared(); }
void hdr_tell(input::SecondShared& s) { s.hdr_scene = hdr::wish.scene.load(); s.hdr_menus = hdr::wish.menus.load(); s.hdr_peak = hdr::wish.peak.load(); s.hdr_black = hdr::wish.black.load(); s.hdr_look = hdr::wish.look.load(); s.hdr = hdr::wish.on ? 2 : 1; }
void hdr_take(const input::SecondShared& s) { if (!s.hdr) return; hdr::wish.scene = s.hdr_scene.load(); hdr::wish.menus = s.hdr_menus.load(); hdr::wish.peak = s.hdr_peak.load(); hdr::wish.black = s.hdr_black.load(); hdr::wish.look = s.hdr_look.load(); hdr::wish.on = s.hdr == 2; }

// ---- the first copy
static std::mutex m; static HANDLE job; static bool runs; static u64 asked, begun; static constexpr u64 STARTS_AT_MOST = 200000000;      // microseconds: longer than any port's own patience in the second copy
 static std::string word;
u32 layout() { auto* s = both(); return s ? s->layout.load() : WHOLE; }
void layout_set(u32 l) { if (auto* s = both(); s && l >= LEFT_RIGHT && l <= TOP_BOTTOM) s->layout = l; }
Step step() { std::lock_guard l(m); auto* s = both(); return !runs || !s ? NOBODY : asked || s->over ? LEAVES : s->shows ? PLAYS : STARTS; }
std::string last_word() { std::lock_guard l(m); return word; }
void end() { std::lock_guard l(m); if (!runs || asked) return; asked = micros(); if (auto* s = both()) s->leaves = 1; gpu::window_part = WHOLE; }
#ifdef _WIN32
static std::wstring wide(const std::string& s) { std::wstring w((size_t)MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), nullptr, 0), 0); MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), w.data(), (int)w.size()); return w; }
static std::string plain(const std::wstring& w) { std::string s((size_t)WideCharToMultiByte(CP_ACP, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_ACP, 0, w.data(), (int)w.size(), s.data(), (int)s.size(), nullptr, nullptr); return s; }
static void watch(HANDLE process) {                                   // until it is gone. The half of the window is given and taken here
    SetThreadDescription(GetCurrentThread(), L"player 2"); auto* s = both(); for (; WaitForSingleObject(process, 10) == WAIT_TIMEOUT;) { std::lock_guard l(m); s->first = (u64)gpu::window(); hdr_tell(*s); gpu::window_part = s->shows && !s->over && !asked ? s->layout.load() : WHOLE; if (!asked && (s->over || s->leaves)) asked = micros(); if (!asked && !s->shows && micros() - begun > STARTS_AT_MOST) { s->leaves = 1; asked = micros(); log("player 2: the second copy never came so far"); }      /* whoever began it, it has six seconds */
        if (asked && micros() - asked > 6000000) { log("player 2: the second copy does not leave by itself and is ended"); TerminateJobObject(job, 1); asked = micros(); } }
    DWORD code = 0; GetExitCodeProcess(process, &code); { std::lock_guard l(m); gpu::window_part = WHOLE; char why[sizeof s->why]; memcpy(why, s->why, sizeof why); why[sizeof why - 1] = 0; word = why; if (word.empty() && !asked) word = "stopped"; log("player 2: the second copy has ended, code %lu%s%s", code, word.empty() ? "" : ": ", word.c_str()); CloseHandle(process); CloseHandle(job); job = nullptr; s->process = 0; s->first = s->second = 0; }
    input::second_end(); std::lock_guard l(m); runs = false; asked = 0;
}
bool begin(const Variables& with, u32 l_) {
    auto* s = both(); std::lock_guard l(m); if (runs || !s || is()) return false; s->shows = s->leaves = s->over = 0; s->second = 0; s->motors = 0; s->first = (u64)gpu::window(); hdr_tell(*s); s->layout = l_ == TOP_BOTTOM ? TOP_BOTTOM : LEFT_RIGHT; memset(s->why, 0, sizeof s->why); word.clear();
    Variables now; if (wchar_t* all = GetEnvironmentStringsW()) { for (const wchar_t* p = all; *p; p += wcslen(p) + 1) { const std::wstring x = p; if (const size_t e = x.find(L'=', 1); e != x.npos) now.push_back({ plain(x.substr(0, e)), plain(x.substr(e + 1)) }); } FreeEnvironmentStringsW(all); }
    const char* own = getenv("TMX_LOG"); std::string folder = own ? own : "build/run/log.txt"; const size_t cut = folder.find_last_of("/\\"); folder = (cut == folder.npos ? std::string() : folder.substr(0, cut + 1)) + "player2"; CreateDirectoryA(folder.c_str(), nullptr); CreateDirectoryA((paths.user + "/player2").c_str(), nullptr);
    Variables v = variables(now, game_file().start, with, paths.user, folder + "/log.txt"); std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return _stricmp(a.first.c_str(), b.first.c_str()) < 0; }); std::wstring block; for (auto& [n, x] : v) block += wide(n + "=" + x) + L'\0'; block += L'\0';
    wchar_t exe[4096]; GetModuleFileNameW(nullptr, exe, 4096); const wchar_t* mine = GetCommandLineW(); const bool packed = program_ends || wcsstr(mine, L" --engine"); std::wstring line = L"\"" + std::wstring(exe) + L"\"" + (packed ? L" --engine" : L"");      /* the launcher's own start is not for the second copy: no setup, no repair, no question, and none of its files */ STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION p{}; JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{}; limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; job = CreateJobObjectW(nullptr, nullptr);
    if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limit, sizeof limit) || !CreateProcessW(exe, line.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, block.data(), nullptr, &si, &p)) { log("player 2: the second copy cannot be started, error %lu", GetLastError()); if (job) CloseHandle(job); job = nullptr; return false; }
    if (!AssignProcessToJobObject(job, p.hProcess)) { log("player 2: the second copy cannot be bound to this one, error %lu", GetLastError()); TerminateProcess(p.hProcess, 1); CloseHandle(p.hThread); CloseHandle(p.hProcess); CloseHandle(job); job = nullptr; return false; }      // it could outlive this one, without a window
    s->process = p.dwProcessId; ResumeThread(p.hThread); CloseHandle(p.hThread); runs = true; asked = 0; begun = micros(); log("player 2: a second copy starts, process %lu", p.dwProcessId); std::thread(watch, p.hProcess).detach(); return true;
}
#else
bool begin(const Variables&, u32) { return false; }                   // not on Linux yet
#endif

// ---- the second copy
bool is() { return input::remote(); }
void plays() { if (auto* s = both(); s && !s->shows) { s->shows = 1; log("player 2: in the game, the window appears"); } }
bool shown() { auto* s = both(); return s && s->shows && !s->over; }
bool leave_asked() { auto* s = both(); return !s || s->leaves; }
void goodbye(const char* why) { if (!is()) return; auto* s = both(); if (!s || s->over) return; snprintf(s->why, sizeof s->why, "%s", why); s->over = 1; log("player 2: leaves, %s", why); 
#ifdef _WIN32
    if (HWND h = gpu::window()) ShowWindowAsync(h, SW_HIDE);
#endif
}
bool follow(HWND own) {
#ifdef _WIN32
    auto* s = both(); if (!s) return false; hdr_take(*s); HWND first = (HWND)s->first.load(); s->second = (u64)own; DWORD id = 0; if (!first || !GetWindowThreadProcessId(first, &id)) return false; static const bool hidden = getenv("TMX_HIDDEN_WINDOW") != nullptr;
    RECT in, half, is_{}; POINT o{ 0, 0 }; if (!GetClientRect(first, &in) || !ClientToScreen(first, &o)) return false; const bool away = IsIconic(first) || (!hidden && !IsWindowVisible(first)), show = !hidden && !away && s->shows && !s->over;
    if (!away && in.right > 1 && in.bottom > 1) { part_of(s->layout, true, in.right, in.bottom, half); OffsetRect(&half, o.x, o.y); GetWindowRect(own, &is_); if (!EqualRect(&half, &is_)) SetWindowPos(own, nullptr, half.left, half.top, half.right - half.left, half.bottom - half.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER); }
    if (!show) { if (IsWindowVisible(own)) ShowWindow(own, SW_HIDE); return true; }
    // Windows lets a program that is not in front put a window above the one in front only if it is one of those that are always on top. So it is one while the first window is in front, and else it lies right above the first one
    const bool front = GetForegroundWindow() == first, on_top = GetWindowLongW(own, GWL_EXSTYLE) & WS_EX_TOPMOST; if (front != on_top) SetWindowPos(own, front ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    if (!front) { HWND above = GetWindow(first, GW_HWNDPREV); if (above != own) SetWindowPos(own, above && !(GetWindowLongW(above, GWL_EXSTYLE) & WS_EX_TOPMOST) ? above : HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER); }
    if (!IsWindowVisible(own)) ShowWindow(own, SW_SHOWNOACTIVATE); return true;
#else
    (void)own; return false;
#endif
}
#ifdef _WIN32
static void pointer(HWND h) {                                         // the first copy's wish changes while the mouse lies still
    static u32 was = 2; const u32 is_ = both() && both()->pointer; if (is_ == was) return; was = is_; POINT p; if (GetCursorPos(&p) && WindowFromPoint(p) == h) SetCursor(is_ ? LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW) : nullptr);
}
static bool events(HWND h, UINT m_, WPARAM a, LRESULT& r) {           // the window has no will of its own: its place, its size and its end come from the first copy, and a click on it is one on the first copy's window
    r = 0; switch (m_) {
    case gpu::kFollow: SetTimer(h, gpu::kFollow, 10, nullptr); follow(h); return true;
    case WM_TIMER: if (a != gpu::kFollow) return false; follow(h); pointer(h); return true;
    case WM_MOUSEACTIVATE: if (auto* s = both()) if (HWND f = (HWND)s->first.load()) SetForegroundWindow(f); r = MA_NOACTIVATE; return true;
    case WM_SETCURSOR: SetCursor(both() && both()->pointer ? LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW) : nullptr); r = TRUE; return true;
    case WM_APP + 79: case WM_DPICHANGED: case WM_SYSKEYDOWN: case WM_SYSCHAR: case WM_KEYDOWN: case WM_CLOSE: case WM_GETMINMAXINFO: return true;      // WM_APP + 79: window_change
    } return false;
}
[[maybe_unused]] static const bool on = [] { if (is()) gpu::window_follows = events; return true; }();
#endif
}
