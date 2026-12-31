// Programs that lie in a file without Cg's head (shaders.cpp, bare_code): the numbers must be those that the chip's side finds for the same program in memory (vertex_code, fragment_code). No card, no game. For the kit's tests/gpu, sources: shaders, state
#include "programs.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
using namespace tmx::rt::gpu;
namespace tmx::rt::gpu { u64 bare_code(const u8* p, size_t bytes, bool fragment, size_t& length); bool raw_program(const State& s, bool fragment, u64 code, std::vector<u8>& text); }
// A scene in floats: what is drawn there must keep its alpha in range, also by the general shaders that stand in while the exact ones are made. And a thread that prepares pipelines goes by the list, whatever is being drawn meanwhile
static u32 without_heads() {                                           // bare_program: what a game's own reader hands over
    u32 wrong = 0; auto check = [&](bool ok, const char* what) { if (!ok) wrong++, printf("WRONG %s\n", what); }; const std::vector<u8> f = { 0x1E, 0x81, 0x01, 0, 0xC8, 0, 0x1C, 0x9D, 0, 0, 0, 0, 0, 0, 0, 0 }; std::vector<u8> v(32); v[0] = v[16] = 0x40; v[31] = 1; Program p;
    check(bare_program(true, 0x8440, f, p) && p.fragment && p.head[10] == 1 && p.control() == 0x40 && p.text == f, "a fragment program, its control only with the bits that count"); check(bare_program(false, 0x8440, v, p) && !p.fragment && p.head[10] == 0 && p.control() == 0 && p.text == v, "a vertex program has none");
    auto longer = f; longer.resize(32); check(!bare_program(true, 0, longer, p), "bytes behind its end"); auto cut = f; cut[1] &= ~1; check(!bare_program(true, 0, cut, p), "no end"); check(!bare_program(true, 0, {}, p), "nothing"); check(!bare_program(true, 0, { f.begin(), f.begin() + 12 }, p), "a piece of an instruction");
    std::vector<u8> many(513 * 16); many.back() = 1; check(!bare_program(false, 0, many, p), "more instructions than the chip has room for"); printf("programs without a head: %u wrong\n", wrong); return wrong;
}
static u32 light_shaders() {
    u32 wrong = 0; auto check = [&](bool ok, const char* what) { if (!ok) wrong++, printf("WRONG %s\n", what); }; auto s = std::make_unique<State>(); auto mem = std::make_unique<TextMemory>(); memset(s.get(), 0, sizeof(State)); s->memory = mem.get();
    Program q{}; q.fragment = true; q.head[10] = 1; q.text = { 0x1E, 0x81, 0x01, 0, 0xC8, 0, 0x1C, 0x9D, 0, 0, 0, 0, 0, 0, 0, 0 };      // MOV h0, h0; end
    place_program(*s, q, mem->text); s->reg[0x220 >> 2] = 1; TextureKind none[kTextures]{}; std::span<const TextureKind, kTextures> all(none);
    const auto general = [&] { return general_fragment(*s).glsl.find("clamp(target0.a, 0.0, 1.0)") != std::string::npos; }; const auto exact = [&] { return translate_fragment(*s, all).glsl.find("clamp(target0.a, 0.0, 1.0)") != std::string::npos; };
    check(translate_fragment(*s, all).glsl.find("target0") != std::string::npos, "the test's own program draws"); check(!general() && !exact(), "a game without such a scene has the line nowhere"); const u64 plain = fragment_key(*s, all);
    scene_place = 0x1000; check(general(), "general shaders of a game with scene_place keep alpha in range"); check(!exact(), "an exact one only where the target holds floats");
    const char* cut = "if (fog.w > 0.0) target0.rgb = min(target0.rgb, vec3(1.0));"; check(general_fragment(*s).glsl.find(cut) != std::string::npos && translate_fragment(*s, all).glsl.find(cut) == std::string::npos, "what is mixed with a scene in floats is cut off at white, by the general shader"); light_target = true; TextureKind other[kTextures]{}; other[5].compare = true; check(translate_fragment(*s, std::span<const TextureKind, kTextures>(other)).glsl.find(cut) != std::string::npos, "and by the exact one"); light_target = false; scene_place = ~0u;
    light_target = true; const u64 lit = fragment_key(*s, all); check(lit != plain && exact(), "drawn into light"); only_the_list = true; check(fragment_key(*s, all) == plain && !exact(), "prepared while light is drawn: as the list says"); s->reg[0x1FEC >> 2] = 0x10000; check(fragment_key(*s, all) == lit && exact(), "prepared for light: also as the list says"); only_the_list = false; light_target = false;
    printf("a scene in floats: %u wrong\n", wrong); return wrong;
}
int main() {
    const u32 light = light_shaders() + without_heads(); std::mt19937 r(7); auto s = std::make_unique<State>(); auto mem = std::make_unique<TextMemory>(); u32 wrong = 0, taken = 0, moved = 0, count[2]{}, constants = 0, jumps = 0, early = 0; static u8 file[1200 * 16 + 64];
    for (int turn = 0; turn < 20000; turn++) for (int k = 0; k < 2; k++) {
        for (u8& x : file) x = (u8)r(); const u32 off = r() % 16 * 4 % 64; u8* p = file + off; const u32 n = 1 + r() % (turn % 10 ? 40 : k ? 900 : 500);
        for (u32 i = 0; i < n; i++) {                                 // plausible words; the end's bit only in the last one, or early under a jump beyond it
            u8* w = p + i * 16; if (k) { w[1] &= ~1; w[8 + 2] &= 0x7F; if (r() % 40 == 0) w[8 + 2] |= 0x80, w[1 + 0] &= ~1; } else { w[15] &= ~1; if (r() % 8) w[4] &= 7; }
        }
        u8* e = p + (n - 1) * 16; if (k) e[1] |= 1; else e[15] |= 1; if (r() % 6 == 0 && n > 4) { (k ? p[(n / 2) * 16 + 1] : p[(n / 2) * 16 + 15]) |= 1; }
        size_t length, room = sizeof file - off; u64 bare = bare_code(p, room, k, length); if (!bare) continue; count[k]++; early += length < n * 16;
        Program q{}; q.fragment = k; q.head[10] = (u8)k; q.text.assign(p, p + length); memset(s.get(), 0, sizeof(State)); s->memory = mem.get(); place_program(*s, q, mem->text); u32 a, b; u64 real = k ? fragment_code(*s, a, b) : vertex_code(*s, a, b);
        if (real != bare) { if (wrong++ < 5) printf("%s program of %zu words: another number\n", k ? "fragment" : "vertex", length / 16); }
        std::vector<u8> back; const bool got = raw_program(*s, k, bare, back); if (!got || back.size() != length || memcmp(back.data(), p, length)) { if (wrong++ < 5) printf("%s program of %zu words: does not come back out of the chip's memory as it went in\n", k ? "fragment" : "vertex", length / 16); } taken++; if (raw_program(*s, k, bare + 1, back)) wrong++, printf("a program with another number was taken\n");
        if (!k && length / 16 < 400) {                                // the same one further back: comes out too, unless it jumps (its targets are places)
            const u32 at = 100; for (u32 i = (u32)(length / 16); i-- > 0;) memcpy(s->program[at + i], s->program[i], 16); memset(s->program, 0, at * 16); s->reg[0x1EA0 >> 2] = at; const u64 there = vertex_code(*s, a, b); if (raw_program(*s, false, there, back)) { moved++; if (back.size() != length || memcmp(back.data(), p, length)) wrong++, printf("a moved vertex program came out changed\n"); } }
        if (size_t l2; bare_code(p, length, k, l2) != bare || l2 != length) wrong++, printf("needs more than its length\n"); if (size_t l2; bare_code(p, length - 16, k, l2)) wrong++, printf("%s: a cut program was taken\n", k ? "fragment" : "vertex");
        if (k) { p[2 + (length / 16 - 1) * 16] ^= 8; size_t l2; u64 other = bare_code(p, room, k, l2); constants += other == bare; p[2 + (length / 16 - 1) * 16] ^= 8; }      // a constant behind the last instruction does not count
    }
    memset(file, 0, sizeof file); size_t l; if (bare_code(file, sizeof file, 0, l) || bare_code(file, sizeof file, 1, l)) wrong++, printf("empty memory is no program\n");
    printf("%u vertex and %u fragment programs without a head, %u ended early, %u ended with a constant; %u wrong\n", count[0], count[1], early, constants, wrong); printf("%u came back out of the chip's memory, %u of them from another place\n", taken, moved); return light || wrong || count[0] < 5000 || count[1] < 5000 || constants < 100 || taken < 10000 || moved < 200;
}
