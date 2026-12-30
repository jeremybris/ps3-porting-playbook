// A game that hands its scene on (scene_follow, light_scene.inc): 8 bits with two samples a pixel, stored with the curve of sRGB; glow is added, a second draw exposes it and cuts it off at white, a third copies it into one of two pictures, and the interface draws that one onto
// the screen a picture later. With HDR the light above white has to come through all of that. The whole way through the chip's commands, with a scene made here: a slope of grey from 0 to 4 across the picture
#include "assembler.h"
#include "hdr.h"
#include "recording.h"
#include "rsx.h"
#include "window.h"
#include <cmath>
#include <cstdarg>
#include <string>
namespace tmx::rt { void log(const char* f, ...) { va_list a; va_start(a, f); printf("    log: "); vprintf(f, a); va_end(a); printf("\n"); fflush(stdout); }
[[noreturn]] void stop(const char* f, ...) { va_list a; va_start(a, f); printf("    STOPPED: "); vprintf(f, a); va_end(a); printf("\n"); fflush(stdout); TerminateProcess(GetCurrentProcess(), 3); abort(); } }
namespace tmx::rt::gpu { bool hdr_window_picture(const Shown& s, u32 width, u32 height, const Cover* v, std::vector<u32>& out); }      // hdr_window.h
using namespace tmx::rt; using namespace tmx::rt::gpu; constexpr u32 W = 1280, H = 720, ROWS = 704, P = 5120, SCENE = 0x1000000, EXPOSED = 0x3000000, COPY[2] = { 0x4000000, 0x4800000 }, SCREEN = 0x2000000, VERTICES = 0x100000, TEXT = 0x200000, RESULT = 0x10000000; constexpr float MOST = 4; constexpr double GLOW = 0.1, MORE = 1.1;
static RecordedMemory mem; static State s{}; static int failed; static u32 number;
static void m(u32 a, u32 v) { chip_method(s, a, v); } static void mf(u32 a, float v) { m(a, std::bit_cast<u32>(v)); }
static void need(bool right, const char* what) { printf("%s %s\n", right ? "right" : "WRONG", what); fflush(stdout); failed += !right; }
static void target(u32 off, u32 pitch, u32 w, u32 h, u32 samples = 0) { m(0x194, 0xFEED0000); m(0x210, off); m(0x20C, pitch); m(0x220, 1); m(0x208, 8 | 1 << 8 | 2 << 5 | samples << 12); m(0x198, 0xFEED0000); m(0x214, 0x8000000); m(0x22C, pitch); m(0x200, w << 16); m(0x204, h << 16); m(0x8C0, w << 16); m(0x8C4, h << 16); m(0x324, 0x01010101); m(0xA00, w << 16); m(0xA04, h << 16); mf(0xA20, w / 2.f); mf(0xA24, h / 2.f); mf(0xA30, w / 2.f); mf(0xA34, h / -2.f); mf(0xA38, 1); }
static void program(const char* text) {                                // the result is H0. The same text lies at the same place in every picture, as in a game
    static std::vector<std::pair<std::string, u32>> known; u32 at = 0; for (auto& k : known) if (k.first == text) at = k.second; if (!at) { at = TEXT + (u32)known.size() * 0x1000; known.push_back({ text, at }); const auto t = fragment_program(text); memcpy(mem.base[LOCAL] + at, t.data(), t.size()); } m(0x1D60, 0x7008400); m(0x8E4, at | 1);
}
static void looks_at(u32 off, u32 pitch, u32 w, u32 h) { m(0x1A00, off); m(0x1A04, 1 << 16 | (0x85 | 0x20) << 8 | 0x29); m(0x1A08, 0x10303); m(0x1A0C, 0x80000000); m(0x1A10, 0xAAE4); m(0x1A14, 0x1012000); m(0x1A18, w << 16 | h); m(0x1840, 1 << 20 | pitch); }
static void draw(u32 vertex = 0) { m(0x1808, 5); m(0x1814, 2 << 24 | vertex); m(0x1808, 0); }
static void blend(u32 from, u32 to) { m(0x314, from | from << 16); m(0x318, to | to << 16); m(0x320, 0x80068006); m(0x310, 1); }
static void setup() {
    const float v[] = { -1, 1, 0, 0, 3, 1, 2, 0, -1, -3, 0, 2, /* a slanted sign at the left */ -1, 1, 0, 0, -0.5f, 1, 0, 0, -1, -7, 0, 0 }; for (u32 i = 0; i < std::size(v); i++) { const u32 x = _byteswap_ulong(std::bit_cast<u32>(v[i])); memcpy(mem.base[LOCAL] + VERTICES + i * 4, &x, 4); }
    const auto p = vertex_program("MOV o0, v0; MOV o7, v8"); m(0x1E9C, 0); for (u32 i = 0; i < p.size(); i++) for (u32 k = 0; k < 4; k++) m(0xB80 + i * 16 + k * 4, p[i][k]); m(0x1EA0, 0); m(0x1FF4, 0x4000); m(0x1FF0, 0x101); for (u32 i = 0; i < 16; i++) m(0x1740 + i * 4, 2); m(0x1740, 0x1022); m(0x1760, 0x1022); m(0x1680, VERTICES); m(0x16A0, VERTICES + 8); mf(0x394, 0); mf(0x398, 1); m(0xA74, 0); m(0xA70, 0);
}
enum What { ALL = 0, SIGN = 1, CPU_COPY = 2 /* the CPU writes the copy that is shown next */, READ_SCENE = 4 /* the scene goes to main memory while it is the target */, SCENE_ONLY = 8, HALF_COPY = 16 /* only the right half is copied, onto grey */ };
static void to_main(u32 from, u32 pitch, u32 bytes, u32 rows) { m(0x2184, 0xFEED0000); m(0x2188, 0xFEED0001); m(0x230C, from); m(0x2310, RESULT); m(0x2314, pitch); m(0x2318, pitch); m(0x231C, bytes); m(0x2320, rows); m(0x2324, 0x101); m(0x2328, 0); chip_before_label(s); }
static void picture(u32 what = ALL) {                                  // as such a game does it: scene, glow, exposure, a copy; the interface shows the copy of the picture before
    number++; const u32 now = COPY[number & 1], before = COPY[~number & 1]; m(0x310, 0); m(0x1A0C, 0);
    target(SCENE, W * 8, W, ROWS, 3); m(0x1FEC, 1); program("MUL H0, f4.xxxx, {4 4 4 4}"); draw(); m(0x1FEC, 0); if (what & READ_SCENE) to_main(SCENE, W * 8, W * 8, ROWS); if (what & SCENE_ONLY) return;
    target(SCENE, W * 8, W * 2, ROWS); blend(1, 1); program("MOV H0, {0.1 0.1 0.1 0.1}"); draw(); m(0x310, 0);
    target(EXPOSED, P, W, ROWS); looks_at(SCENE, W * 8, W * 2, ROWS); program("TEX H0, f4, T0; MUL H0.xyz, H0, {1.1 1.1 1.1 1.1}; MIN H0.xyz, H0, {1 1 1 1}"); draw();
    target(now, P, W, ROWS); if (what & HALF_COPY) { m(0x1D90, 0xFF808080); m(0x1D94, 0xF0); m(0x8C0, W / 2 << 16 | W / 2); } looks_at(EXPOSED, P, W, ROWS); program("TEX H0, f4, T0"); draw();
    if (what & CPU_COPY) for (u32 i = 0; i < P * ROWS; i++) mem.base[LOCAL][before + i] = 0x80;
    target(SCREEN, P, W, H); blend(0x0302, 0x0303); looks_at(before, P, W, ROWS); program("TEX H0, f4, T0; MOV H0.w, {1 1 1 1}"); draw(); m(0x1A0C, 0); if (what & SIGN) { program("MOV H0, {3 3 3 1}; MIN H0.xyz, H0, {1 1 1 1}; MUL H0.xyz, H0, {0.5 0.5 0.5 0.5}"); draw(3); } m(0x310, 0);
}
static void flip() { chip_flip(s, { LOCAL, SCREEN, P, W, H }); }
static double nits_of(u32 code) { const double e = code / 1023., q = std::pow(e, 1 / 78.84375); return 10000 * std::pow(std::max(q - 0.8359375, 0.) / (18.8515625 - 18.6875 * q), 1 / 0.1593017578125); }
static double value(u32 x) { return MOST * (x + 0.5) / W; } static double curve(double v) { return v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1 / 2.4) - 0.055; }
static double plain(double v) { return std::min(MORE * std::min(curve(std::min(v, 1.)) + GLOW, 1.), 1.); } static double open_(double v) { return MORE * (curve(v) + GLOW); } static double grey(double) { return 128 / 255.; } static double sign(double) { return 0.5; }
static bool eight(const char* what, double (*want)(double) = plain) {  // the game's own picture, whatever HDR does
    to_main(SCREEN, P, P, H); double worst = 0; for (u32 y = 5; y < H; y += 97) for (u32 x = 0; x < W; x++) { const u8* p = mem.base[MAIN] + RESULT + y * P + x * 4; for (int c = 1; c < 4; c++) worst = std::max(worst, std::abs(p[c] / 255. - want(value(x)))); }
    if (worst > 0.016) printf("      %s: off by %.4f\n", what, worst); return worst <= 0.016;
}
static double light(double (*want)(double), u32 from = 0, u32 to = W, double scene = 200, double peak = 10000) {      // how far what goes to the window is from what it should be, in parts. 8 nits more: the draws look at one of the two samples, a quarter of a pixel beside the middle, and the curve is steep in the dark
    std::vector<u32> px; if (!hdr_window_picture({ LOCAL, SCREEN, P, W, H }, W, H, nullptr, px) || px.size() != W * H) return 1e9; double worst = 0; u32 at = 0; const double knee = std::max(peak * 0.5, std::min(scene, peak * 0.8));
    for (u32 y = 5; y < H; y += 97) for (u32 x = from; x < to; x++) { double n = std::pow(want(value(x)), 2.2) * scene; if (n > knee) n = knee + (peak - knee) * (1 - std::exp(-(n - knee) / (peak - knee))); const u32 c = px[y * W + x]; for (int k = 0; k < 3; k++) if (const double d = std::abs(nits_of(c >> k * 10 & 1023) - n) / (n + 8); d > worst) worst = d, at = x; }
    if (worst > 0.05) printf("      off by %.3f at %u (%.3f): %.2f nits instead of %.2f\n", worst, at, value(at), nits_of(px[5 * W + at] & 1023), std::pow(want(value(at)), 2.2) * scene); return worst;
}
static bool same_scene() { for (u32 y = 3; y < ROWS; y += 97) for (u32 x = 0; x < W * 2; x++) { const u8* p = mem.base[MAIN] + RESULT + y * W * 8 + x * 4; if (std::abs(p[2] / 255. - curve(std::min(value(x / 2), 1.))) > 0.016) { printf("      the scene in memory at %u: %u\n", x, p[2]); return false; } } return true; }
int main(int n, char** v) {                                            // general: the draws take the general programs wherever they can (TMX_PIPES), which know nothing of the open clamps
    if (n > 1) _putenv(("TMX_PIPES=" + std::string(v[1])).c_str()); scene_follow[0] = W; scene_follow[1] = ROWS; hdr::one_white = true; Settings set; set.window = false; set.vsync = false; set.check = true; s.memory = &mem; chip_start(s, set); if (!device.device) return 2; setup();
    for (int i = 0; i < 3; i++) { picture(); if (i == 2) need(eight("SDR"), "without HDR the picture is the game's"); flip(); }
    hdr::wish.on = true; hdr::active = true; hdr::wish.peak = 10000; flip(); for (int i = 0; i < 3; i++) { picture(); if (i == 2) { need(eight("HDR"), "the game's own picture stays the same"); need(light(open_) < 0.05, "light above white comes through glow, exposure and copy; up to white it is the same"); } else flip(); }
    hdr::wish.peak = 600; need(light(open_, 0, W, 200, 600) < 0.05, "it bends into the display's peak"); hdr::wish.peak = 10000; hdr::wish.scene = 120; need(light(open_, 0, W, 120) < 0.05, "white is as bright as the player wants"); hdr::wish.scene = 200; flip();
    { bool all = true; for (int i = 0; i < 8; i++) { picture(); all &= light(open_) < 0.05; flip(); } need(all, "in every picture, out of both copies: nothing flickers"); }
    picture(SIGN); need(light(sign, 0, W * 3 / 16 - 8) < 0.05, "a sign covers the light, as bright as paper white makes it, and what its own program cuts off at white stays cut off"); need(light(open_, W / 4 + 2) < 0.05, "and beside it nothing changes"); flip();
    hdr::wish.scene = 120; picture(SIGN); need(light(sign, 0, W * 3 / 16 - 8, 120) < 0.05, "and it follows paper white"); hdr::wish.scene = 200; flip();
    picture(CPU_COPY); { const bool e = eight("the CPU's copy", grey); flip(); need(e && light(grey) < 0.05, "a copy that the CPU has written over has no light any more"); } picture(); need(light(open_) < 0.05, "the other one still has"); flip(); picture(); need(light(open_) < 0.05 && eight("later"), "and the next one again"); flip();
    picture(HALF_COPY); flip(); picture(); need(light(grey, 0, W / 2 - 2) < 0.05 && light(open_, W / 2 + 2) < 0.05, "a copy over half of a picture: the light there, and beside it what was there"); flip();
    picture(READ_SCENE | SCENE_ONLY); need(same_scene(), "a scene that goes to memory while it is drawn is the game's own, complete"); flip(); picture(); flip(); picture(); need(light(open_) < 0.05, "a picture with nothing but a scene does no harm"); flip();
    hdr::active = false; hdr::wish.on = false; flip(); picture(); need(eight("SDR again"), "switched off: as before"); flip(); hdr::active = true; hdr::wish.on = true; flip(); picture(); flip(); picture(); need(light(open_) < 0.05 && eight("HDR again"), "and on again"); flip();
    if (n < 2) need(!validation_messages, "the validation layer has nothing to say");      /* it does not know that a general program looks at a texture as one kind only (shader_test.cpp) */ printf("%d wrong\n", failed); fflush(stdout); chip_stop(); TerminateProcess(GetCurrentProcess(), failed ? 1 : 0);
}
