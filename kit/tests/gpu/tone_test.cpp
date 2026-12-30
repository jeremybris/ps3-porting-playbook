// A game whose scene is a picture with floats that one last draw brings into 8 bits (scene_tone, light_scene.inc): with HDR what that draw's program cuts off at white is kept. The whole way through the chip's commands, with a scene made here:
// a slope of grey from 0 to 4 across the picture. The program of the last draw has what such programs have: a clamp of the whole colour, a clamp of a share, and one of alpha.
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
using namespace tmx::rt; using namespace tmx::rt::gpu; constexpr u32 W = 1280, H = 720, P = 5120, SCENE = 0x1000000, SCREEN = 0x2000000, VERTICES = 0x100000, TEXT = 0x200000, RESULT = 0x10000000; constexpr float MOST = 4;
static RecordedMemory mem; static State s{}; static int failed;
static void m(u32 a, u32 v) { chip_method(s, a, v); } static void mf(u32 a, float v) { m(a, std::bit_cast<u32>(v)); }
static void need(bool right, const char* what) { printf("%s %s\n", right ? "right" : "WRONG", what); fflush(stdout); failed += !right; }
static void target(u32 off, u32 format, u32 pitch, u32 w = W) { m(0x194, 0xFEED0000); m(0x210, off); m(0x20C, pitch); m(0x220, 1); m(0x208, format | 1 << 8 | 2 << 5); m(0x198, 0xFEED0000); m(0x214, 0x8000000); m(0x22C, P); m(0x200, w << 16); m(0x204, H << 16); m(0x8C0, w << 16); m(0x8C4, H << 16); m(0x324, 0x01010101); m(0xA00, w << 16); m(0xA04, H << 16); mf(0xA20, w / 2.f); mf(0xA24, H / 2.f); mf(0xA30, w / 2.f); mf(0xA34, H / -2.f); mf(0xA38, 1); }
static void program(const char* text) { static u32 at = TEXT; const auto t = fragment_program(text); memcpy(mem.base[LOCAL] + at, t.data(), t.size()); m(0x1D60, 0x7008400); m(0x8E4, at | 1); at += 0x1000; }      // the result is H0
static void looks_at(u32 off, u32 format, u32 pitch) { m(0x1A00, off); m(0x1A04, 1 << 16 | (format | 0x20) << 8 | 0x29); m(0x1A08, 0x10303); m(0x1A0C, 0x80000000); m(0x1A10, 0xAAE4); m(0x1A14, 0x1012000); m(0x1A18, W << 16 | H); m(0x1840, 1 << 20 | pitch); }
static void draw(u32 vertex = 0) { m(0x1808, 5); m(0x1814, 2 << 24 | vertex); m(0x1808, 0); }
static void setup() {
    const float v[] = { -1, 1, 0, 0, 3, 1, 2, 0, -1, -3, 0, 2, /* a slanted sign at the left */ -1, 1, 0, 0, -0.5f, 1, 0, 0, -1, -7, 0, 0 }; for (u32 i = 0; i < std::size(v); i++) { const u32 x = _byteswap_ulong(std::bit_cast<u32>(v[i])); memcpy(mem.base[LOCAL] + VERTICES + i * 4, &x, 4); }
    const auto p = vertex_program("MOV o0, v0; MOV o7, v8"); m(0x1E9C, 0); for (u32 i = 0; i < p.size(); i++) for (u32 k = 0; k < 4; k++) m(0xB80 + i * 16 + k * 4, p[i][k]); m(0x1EA0, 0); m(0x1FF4, 0x4000); m(0x1FF0, 0x101); for (u32 i = 0; i < 16; i++) m(0x1740 + i * 4, 2); m(0x1740, 0x1022); m(0x1760, 0x1022); m(0x1680, VERTICES); m(0x16A0, VERTICES + 8); mf(0x394, 0); mf(0x398, 1); m(0xA74, 0); m(0xA70, 0);
}
static const char* const TONE = "TEX H0, f4, T0; ADD_sat H1.xy, H0, H0; ADD_sat H2.xyz, H0, {0 0 0 0}; ADD_sat H0.w, H0, H0; MUL H2.xyz, H2, H1.xxxx; MUL H0.xyz, H2, {0.8 0.8 0.8 0.8}";      // 0.8 * clamp(v) * clamp(2v): the second one is a share and stays closed. 0.8: so that a clamp that is open where it must not be shows in 8 bits, too
enum Kind { ORDINARY, BLENDED, FROM_BYTES, TWICE, AGAIN, THROUGH };
static void picture(Kind k, bool sign) {
    m(0x310, 0); target(SCENE, 0xB, W * 8); program("MUL H0, f4.xxxx, {4 4 4 4}"); draw(); if (k == FROM_BYTES) { target(SCENE + 0x1000000, 8, P); program("MUL H0, f4.xxxx, {4 4 4 4}"); draw(); }
    if (k == THROUGH) { target(SCENE + 0x2000000, 0xB, W * 8); looks_at(SCENE, 0x9A, W * 8); program("TEX H0, f4, T0; MUL H0, H0, {0.5 0.5 0.5 0.5}"); draw(); }
    target(SCREEN, 8, P); if (k == FROM_BYTES) looks_at(SCENE + 0x1000000, 0x85, P); else looks_at(SCENE, 0x9A, W * 8); program(TONE); if (k == BLENDED) { m(0x314, 0x00010001); m(0x318, 0); m(0x320, 0x80068006); m(0x310, 1); } draw(); m(0x310, 0); if (k == TWICE) { program("TEX H0, f4, T0; MOV_sat H0, {3 3 3 3}"); draw(); } if (k == AGAIN) draw();
    m(0x1A0C, 0); if (sign) { m(0x314, 0x03020302); m(0x318, 0x03030303); m(0x320, 0x80068006); m(0x310, 1); program("MOV H0, {1 1 1 1}"); draw(3); m(0x310, 0); }
}
static void flip() { chip_flip(s, { LOCAL, SCREEN, P, W, H }); }
static double nits_of(u32 code) { const double e = code / 1023., q = std::pow(e, 1 / 78.84375); return 10000 * std::pow(std::max(q - 0.8359375, 0.) / (18.8515625 - 18.6875 * q), 1 / 0.1593017578125); }
static double value(u32 x) { return MOST * (x + 0.5) / W; } static double plain(double v) { return 0.8 * std::min(v, 1.) * std::min(2 * v, 1.); } static double open_(double v) { return 0.8 * v * std::min(2 * v, 1.); }
static bool eight(const char* what) {                                  // the game's own picture, whatever HDR does
    m(0x2184, 0xFEED0000); m(0x2188, 0xFEED0001); m(0x230C, SCREEN); m(0x2310, RESULT); m(0x2314, P); m(0x2318, P); m(0x231C, W * 4); m(0x2320, H); m(0x2324, 0x101); m(0x2328, 0); chip_before_label(s); double worst = 0; for (u32 y = 5; y < H; y += 97) for (u32 x = 0; x < W; x++) { const u8* p = mem.base[MAIN] + RESULT + y * P + x * 4; for (int c = 1; c < 4; c++) worst = std::max(worst, std::abs(p[c] / 255. - plain(value(x)))); }
    if (worst > 0.012) printf("      %s: off by %.4f\n", what, worst); return worst <= 0.012;
}
static double light(double (*want)(double), u32 from = 0, u32 to = W, double scene = 200, double peak = 10000) {      // how far what goes to the window is from what it should be, in parts
    std::vector<u32> px; if (!hdr_window_picture({ LOCAL, SCREEN, P, W, H }, W, H, nullptr, px) || px.size() != W * H) return 1e9; double worst = 0; u32 at = 0; const double knee = std::max(peak * 0.5, std::min(scene, peak * 0.8));
    for (u32 y = 5; y < H; y += 97) for (u32 x = from; x < to; x++) { double n = std::pow(want(value(x)), 2.2) * scene; if (n > knee) n = knee + (peak - knee) * (1 - std::exp(-(n - knee) / (peak - knee))); const u32 c = px[y * W + x]; for (int k = 0; k < 3; k++) if (const double d = std::abs(nits_of(c >> k * 10 & 1023) - n) / (n + 2); d > worst) worst = d, at = x; }
    if (worst > 0.04) printf("      off by %.3f at %u (%.3f)\n", worst, at, value(at)); return worst;
}
int main(int n, char** v) {                                            // general: the draws take the general programs wherever they can (TMX_PIPES), which know nothing of the open clamps
    if (n > 1) _putenv(("TMX_PIPES=" + std::string(v[1])).c_str()); scene_tone = true; Settings set; set.window = false; set.vsync = false; set.check = true; s.memory = &mem; chip_start(s, set); if (!device.device) return 2; setup();
    VkImage image; u32 w, h; for (int i = 0; i < 2; i++) { picture(ORDINARY, false); if (i) need(eight("SDR"), "without HDR the picture is the game's"); need(!scene_light(image, w, h), "and there is no light picture"); flip(); }
    hdr::wish.on = true; hdr::active = true; hdr::wish.peak = 10000; flip(); picture(ORDINARY, false); need(scene_light(image, w, h) && w == W && h == H, "with HDR there is one as soon as the last draw is made"); need(eight("HDR"), "the game's own picture stays the same");
    need(light(open_) < 0.04, "light above white is kept, up to white it is the same, and a share stays a share"); hdr::wish.peak = 600; need(light(open_, 0, W, 200, 600) < 0.04, "it bends into the display's peak"); hdr::wish.peak = 10000; hdr::wish.scene = 120; need(light(open_, 0, W, 120) < 0.04, "white is as bright as the player wants"); hdr::wish.scene = 200; flip();
    picture(ORDINARY, true); need(light([](double) { return 1.; }, 0, W * 3 / 16 - 8) < 0.04, "a sign covers the light, at the brightness of the signs"); need(light(open_, W / 4 + 2) < 0.04, "and beside it nothing changes"); flip();
    picture(TWICE, false); need(light([](double) { return 1.; }) < 0.04, "what is drawn over it later is no second scene, although it looks at the same picture"); flip();
    picture(AGAIN, false); need(eight("twice the same draw"), "the same draw once more: 8 bits as ever"); need(light(plain) < 0.05, "and with HDR its clamps are closed again"); flip();
    picture(THROUGH, false); need(light(open_) < 0.04 && eight("through floats"), "a draw from floats into floats, as for glow, is not the last one"); flip();
    picture(BLENDED, false); need(!scene_light(image, w, h), "a draw that blends is not the last one of a scene"); flip(); picture(FROM_BYTES, false); need(!scene_light(image, w, h) && light(plain) < 0.05, "nor is one that looks at 8 bits: it is shown as in SDR"); flip();
    picture(ORDINARY, false); need(light(open_) < 0.04 && eight("HDR, later"), "the next picture has its light again, and its 8 bits"); flip(); hdr::active = false; hdr::wish.on = false; flip(); picture(ORDINARY, false); need(eight("SDR again") && !scene_light(image, w, h), "switched off: as before");
    if (n < 2) need(!validation_messages, "the validation layer has nothing to say");      /* it does not know that a general program looks at a texture as one kind only (shader_test.cpp) */ printf("%d wrong\n", failed); fflush(stdout); chip_stop(); TerminateProcess(GetCurrentProcess(), failed ? 1 : 0);
}
