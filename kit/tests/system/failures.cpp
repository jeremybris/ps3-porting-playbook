// The report of the port's own failures: this program starts itself, fails in one way after the other and looks at what the report says. It must name the module, the thread and the way there, and it must end, also on a ruined stack
#include "test.h"
#include <intrin.h>
#include <thread>
namespace tmx::rt { void failures_start(); void invalid_watch(); }
#pragma clang diagnostic ignored "-Winfinite-recursion"
__declspec(noinline) static int deeper(volatile char* p) { volatile char b[4000]; b[0] = p ? p[0] : 0; return deeper(b) + b[0]; }
__declspec(noinline) static void ruin() { volatile char* p = (volatile char*)_AddressOfReturnAddress(); for (int i = 0; i < 3000; i++) p[i] = 0x41; *(volatile int*)0x10 = 1; }
// its caller is found by way of a register that is no longer right: Windows' own code for the way up fails there, inside the report
__declspec(noinline) static void frame(size_t n) { volatile char* p = (volatile char*)_alloca(n); p[0] = p[n - 1] = 1; __asm__ volatile("movq $0x1000, %%rbp\n movl $1, 0x10" ::: "memory"); }
static void fail(const std::string& how) {
    failures_start(); if (how == "own") *(volatile int*)0x10 = 1; if (how == "guest") g[0x7FF00000] = 1; if (how == "nowhere") ((void (*volatile)())0x10)(); if (how == "ruined") ruin(); if (how == "frame") frame(strlen(how.c_str()) * 100); if (how == "deep") deeper(nullptr);
    if (how == "windows") { auto f = (void(WINAPI*)(void*, size_t, int))(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlFillMemory"); f((void*)0x10, 100, 1); }
    if (how == "named") std::thread([] { SetThreadDescription(GetCurrentThread(), L"a helper"); *(volatile int*)0x10 = 1; }).join(); if (how == "nameless") { CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { *(volatile int*)0x10 = 1; return 0; }, nullptr, 0, nullptr)); Sleep(20000); }
}
static void failures(Ppu& c) {
    if (const char* how = getenv("TMX_FAILS"); how && *how) {
        if (!strcmp(how, "places")) { _putenv("TMX_PLACES=1"); const u32 a = mem(256); st32(g + a + 252, 0x1234ABCD); c.r[5] = a; c.r[6] = 0x7FF00000; stop("a stop with places"); }      // r6: no memory there, which must not end the report
        fail(how); return; }
    char me[MAX_PATH]; GetModuleFileNameA(nullptr, me, MAX_PATH);
    auto child = [&](const char* how, int& code) {
        _putenv((std::string("TMX_FAILS=") + how).c_str()); std::string t; u64 a = micros(); FILE* f = /* cmd takes the outer quotes away: the name of a game may hold & or () */ _popen(("\"\"" + std::string(me) + "\" failures\"").c_str(), "rb"); char b[4096];
        for (size_t n; f && (n = fread(b, 1, sizeof b, f)) > 0;) t.append(b, n); code = f ? _pclose(f) : -1; _putenv("TMX_FAILS="); CHECK(micros() - a < 15000000); return t; };
    struct { const char* how; int code; const char* words[4]; } all[] = {
        { "own", 3, { "the port itself failed: exception C0000005 at exe+", "write to address 10, thread ", "; came from exe+", " < exe+" } }, { "guest", 3, { "write to guest address 7FF00000, which has no memory (host code at exe+", "; came from exe+", " < exe+" } },
        { "windows", 3, { "C0000005 at ntdll.dll+", "; came from ntdll.dll+", " < exe+" } }, { "nowhere", 3, { "C0000005 at no module at 10, jump to address 10", "came from no module at 10 < exe+" } }, { "named", 3, { "thread \"a helper\" (", "; came from exe+" } },
        { "nameless", 3, { "thread without a name (", "started at exe+", "; came from exe+" } }, { "ruined", 3, { "C0000005 at exe+", "; came from exe+" } }, { "frame", 3, { "C0000005 at exe+", "; came from exe+" } },
        { "places", 3, { "STOPPED: a stop with places", "registers", "r5 ", " 1234ABCD" } },
        { "deep", 4, { "host stack overflow at exe+", "; came from exe+", " < exe+" } } };
    for (auto& x : all) { int code; std::string t = child(x.how, code); bool good = code == x.code; for (auto* w : x.words) good &= !w || t.find(w) != t.npos;
        if (x.code == 3) { const size_t end = t.rfind("== stopped: "), said = t.find("STOPPED: "); good &= end != t.npos && said != t.npos && t.compare(end + 12, 18, t, said + 9, 18) == 0; }      // the end of a log says why too
        CHECK(good); if (!good) printf("  %s: exit %d\n%s\n", x.how, code, t.substr(0, 1500).c_str()); }
}
// What a run is asked to say or to pretend, each in a program of its own, because it counts from the start: TMX_INVALID (the places where a number that is none comes into being) and TMX_PC_ON_FOR
__declspec(noinline) static double over(volatile double* x) { return x[0] / x[1]; }
static std::string itself(const char* test, const char* name, const char* value) {
    char me[MAX_PATH]; GetModuleFileNameA(nullptr, me, MAX_PATH); _putenv_s("TMX_ASKED", "1"); _putenv_s(name, value); std::string t; char b[4096]; FILE* f = _popen(("\"\"" + std::string(me) + "\" " + test + "\"").c_str(), "rb"); for (size_t n; f && (n = fread(b, 1, sizeof b, f)) > 0;) t.append(b, n); if (f) _pclose(f); _putenv_s(name, ""); _putenv_s("TMX_ASKED", ""); return t;
}
static void invalid_numbers(Ppu& c) {
    (void)c; if (getenv("TMX_ASKED")) {
        failures_start(); invalid_watch(); volatile double zero[2] = { 0, 0 }, fine[2] = { 1, 2 }; volatile double none = 0; over(fine); for (int i = 0; i < 3; i++) none = over(zero); none = none + 1;      // one place, three times; then it is only passed on
        volatile double less = -1; none = _mm_cvtsd_f64(_mm_sqrt_pd(_mm_set1_pd(less))); log("through, %d", none != none); return; }
    const std::string t = itself("invalidnumbers", "TMX_INVALID", "1"); CHECK(t.find("invalid number, place 1: exe+") != t.npos && t.find("; came from exe+") != t.npos && t.find("invalid number, place 2: exe+") != t.npos && t.find("place 3") == t.npos && t.find("through, 1") != t.npos); if (bad) printf("%s\n", t.substr(0, 1500).c_str());
}
static void pc_on_for(Ppu& c) {
    (void)c; if (getenv("TMX_ASKED")) { log("on for %llu s", timebase() / 79800000); return; }
    const std::string t = itself("pconfor", "TMX_PC_ON_FOR", "300000"); const size_t i = t.find("on for "); const u64 s = i == t.npos ? 0 : strtoull(&t[i + 7], nullptr, 10); CHECK(s >= 300000 && s < 300060);
}
static Test t1("failures", failures), t2("invalidnumbers", invalid_numbers), t3("pconfor", pc_on_for);
