// Split-screen: each half of the window has a shape of its own (0.8 beside each other on 16:10, 3.2 above each other), and the game draws for it. The game itself can do 4:3 and 16:9; between the two stands one number, and that takes any value.
// The view keeps its height and becomes narrower or wider. Signs keep their shape, stay at their edges, and are smaller where the picture is narrower than 4:3. Films lie in the middle with black around them.
// TMX_SHAPE=0.8: this shape without split-screen, for tests.
#include "shape.h"
#include "game.h"
#include "own.h"
#include "second.h"
#include "window.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
namespace tmx::rt {
extern std::atomic<float> picture_shape, window_shape;
static Own signs_turn, sign_place; static constexpr float CONSOLE = 16 / 9.f; static float shape = CONSOLE;
static float single(const u8* m, u32 at) { return std::bit_cast<float>((u32)ld32(m + at)); } static void put(u8* m, u32 at, float v) { st32(m + at, std::bit_cast<u32>(v)); }
static float wanted() {                                               // 0: the console's
    static const float test = [] { const char* e = getenv("TMX_SHAPE"); return e ? (float)atof(e) : 0.f; }(); if (test > 0) return test;
    if (!second::is() && !gpu::window_part) return 0; const float s = window_shape; return s > 0 ? std::round(std::clamp(s, 0.5f, 4.f) * 200) / 200 : 0;
}
static void lay_out(Ppu& c, u8* m) {                                  // every sign finds its place again. A child reads its parent's place, so as often as signs lie in each other
    const u32 g_ = ld32(m + 0x1ADD100), all = g_ ? ld32(m + g_ + 0x68) : 0, list = all ? ld32(m + all + 0x44) : 0; if (!list) return; const u32 n = std::min<u32>(ld32(m + all + 0x4C), 0x4000);
    u64 r[32], lr = c.lr, ctr = c.ctr; double f[14]; memcpy(r, c.r, sizeof r); for (int i = 0; i < 14; i++) f[i] = c.f[i];
    for (int pass = 0; pass < 4; pass++) for (u32 i = 0; i < n; i++) if (const u32 w = ld32(m + list + 4 * i)) { const u32 d = ld32(m + ld32(m + w) + 0x50); c.r[1] = r[1] - 0x100; c.r[2] = ld32(m + d + 4); c.r[3] = w; g_code[(ld32(m + d) - g_code_begin) / 4](c, m); }
    memcpy(c.r, r, sizeof r); c.lr = lr; c.ctr = ctr; for (int i = 0; i < 14; i++) c.f[i] = f[i];
}
static TM_FUNC(own_signs_turn) {
    const float w = wanted(), a = w > 0 ? w : CONSOLE; static bool touched; if (w > 0 || touched) {
        touched = w > 0; put(m, 0x1C0164C, a); put(m, 0x1C01650, CONSOLE / a); for (u32 view : { 0x1BFEAD8u, 0x1BFF948u }) put(m, view, 1.5f * std::min(1.f, a / (4 / 3.f)));      /* the whole picture's, and the player's own, by which signs and their texts go */ picture_shape = w; if (a != shape) { shape = a; log("the picture's shape is %.3f", a); lay_out(c, m); } }
    signs_turn(c, m);
}
static TM_FUNC(own_sign_place) {                                      // (sign): from its place in 640 x 480 (+20 to +2C), its anchors (+5C, +60) and its kind (+58) to its place on the screen
    const u32 w = (u32)c.r[3]; if (shape == CONSOLE) return sign_place(c, m); const u32 kind = ld32(m + w + 0x58); const bool flash = ld32(m + w) == 0xF763A0, cover = flash && kind == 1 && !strncmp((const char*)m + w + 0x120, "loadingscreen", 13), film = kind == 2 || kind == 3 || (kind == 1 && flash && !cover);      // 1 fills the screen: right for a colour or a black ground, wrong for a Flash film, but for the one that hides the world while it loads or fades: that has to cover all of it
    if (film) {
        const u32 anchor[3] = { ld32(m + w + 0x58), ld32(m + w + 0x5C), ld32(m + w + 0x60) }; const u8 how = m[w + 0x50]; u8 place[16]; memcpy(place, m + w + 0x20, 16);
        if (shape < CONSOLE) st32(m + w + 0x58, 2); else { st32(m + w + 0x58, 0); st32(m + w + 0x5C, 2); st32(m + w + 0x60, 3); m[w + 0x50] = 0; put(m, w + 0x20, 640 - 426.667f); put(m, w + 0x24, 0); put(m, w + 0x28, 640 + 426.667f); put(m, w + 0x2C, 480); }
        sign_place(c, m); for (int i = 0; i < 3; i++) st32(m + w + 0x58 + 4 * i, anchor[i]); m[w + 0x50] = how; memcpy(m + w + 0x20, place, 16); return; }
    const float k = std::min(1.f, shape / (4 / 3.f)); if (kind || k == 1 || !m[w + 0x50]) return sign_place(c, m);
    u8 place[16]; memcpy(place, m + w + 0x20, 16); const u32 across = ld32(m + w + 0x5C), down = ld32(m + w + 0x60); const auto smaller = [&](u32 a, u32 b, float fixed) { put(m, a, fixed + (single(m, a) - fixed) * k); put(m, b, fixed + (single(m, b) - fixed) * k); };
    const float x0 = single(m, w + 0x20), y0 = single(m, w + 0x24), x1 = single(m, w + 0x28), y1 = single(m, w + 0x2C); smaller(w + 0x20, w + 0x28, across == 0 ? x0 : across == 1 ? x1 : (x0 + x1) / 2); smaller(w + 0x24, w + 0x2C, down == 3 ? y0 : down == 4 ? y1 : (y0 + y1) / 2);
    sign_place(c, m); memcpy(m + w + 0x20, place, 16);
}
void shape_ready() { signs_turn.take(0x5B6A20, own_signs_turn); sign_place.take(0x5E6D78, own_sign_place); }
}
