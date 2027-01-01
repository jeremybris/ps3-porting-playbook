// A game whose files the search cannot read shows its programs when it opens them (program_opened): their first draw must not wait, and the next start must know them.
//     opened_test STORE first     an empty store: the programs are opened, then drawn
//     opened_test STORE again     the same store: drawn at once, nothing is opened
//     opened_test STORE step      the same store: the step before the first start is known as done, and doing it once more works. Nothing of all this is in a file of the game
//     opened_test STORE own       an empty store and a game with a reader of its own (own_programs): nothing is opened, no draw waits, and the list is kept under the reader's number
//     opened_test STORE own_again the same store: the reader is not asked again; own_newer: with another number it is; own_bad: one that fails serves the run, but nothing is kept, and the step says why it stops
//     opened_test STORE twice     the same store, with every kept program in it twice and a game program that holds none of them: it is not searched for what is kept, and what is there twice is kept once
//     opened_test STORE step more the step once more, when an earlier search had found in the game program what was met as well
//     opened_test STORE undrawn   an empty store: opened, never drawn, kept all the same
#include "assembler.h"
#include "pipes.h"
#include "programs.h"
#include "rsx.h"
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <thread>
static std::atomic<int> searches;
namespace tmx::rt { void log(const char* f, ...) { searches += strstr(f, "were found without a head") != nullptr; va_list a; va_start(a, f); printf("    log: "); vprintf(f, a); va_end(a); printf("\n"); fflush(stdout); }
[[noreturn]] void stop(const char* f, ...) { va_list a; va_start(a, f); printf("    STOPPED: "); vprintf(f, a); va_end(a); printf("\n"); fflush(stdout); TerminateProcess(GetCurrentProcess(), 3); abort(); } }
using namespace tmx::rt; using namespace tmx::rt::gpu;
static int failed; static void need(bool right, const char* what) { printf("%s %s\n", right ? "right" : "WRONG", what); fflush(stdout); failed += !right; }
static std::vector<u8> head(bool fragment, u32 bytes, u8 flags) { std::vector<u8> h(32); memcpy(h.data(), "CGB", 4); h[8] = (u8)(bytes >> 8); h[9] = (u8)bytes; h[10] = fragment; h[11] = flags; return h; }
static std::vector<u8> vertex(const char* text, u8 flags) { auto w = vertex_program(text); auto r = head(false, (u32)w.size() * 16, flags); for (auto& i : w) for (u32 x : i) for (int s = 24; s >= 0; s -= 8) r.push_back((u8)(x >> s)); return r; }
static std::vector<u8> fragment(const char* text, u8 flags) { auto t = fragment_program(text); auto r = head(true, (u32)t.size(), flags); r.insert(r.end(), t.begin(), t.end()); return r; }
// the same program with the older head: that, `parameters` of 48 bytes, the part that says how many instructions, and the text
static std::vector<u8> older(const std::vector<u8>& v, u32 parameters) {
    const u32 n = (u32)v.size() - 32, part = 32 + parameters * 48, text = part + 32; std::vector<u8> r(text + n); auto w = [&](u32 at, u32 x) { for (int i = 0; i < 4; i++) r[at + i] = (u8)(x >> (24 - i * 8)); }; const u32 h[8] = { 0x1B5B, 6, text + n, parameters, 32, part, n, text };
    for (u32 i = 0; i < 8; i++) w(i * 4, h[i]); w(part, n / 16); memcpy(&r[text], &v[32], n); return r;
}
template <class F> static bool soon(const F& f) { for (int i = 0; i < 1000; i++) { if (f()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(10)); } return false; }
static Pipe* draw(const std::vector<u8>& v, const std::vector<u8>& f, u32 blend, u32 branches = 0, u32 planes = 0) {       // what a draw with these two asks for
    static auto text = std::make_unique<tmx::rt::gpu::TextMemory>(); static auto s = std::make_unique<State>(); memset((void*)s.get(), 0, sizeof(State)); s->memory = text.get(); Program p; if (!program_from(v.data(), p)) return nullptr; place_program(*s, p, text->text); if (!program_from(f.data(), p)) return nullptr; place_program(*s, p, text->text);
    s->reg[0x1D60 >> 2] = p.control(); s->reg[0x220 >> 2] = 1; s->reg[0x208 >> 2] = 8; s->reg[0x1FF4 >> 2] = 0x3FFFFF; s->reg[0x1FF8 >> 2] = branches; s->reg[0x1478 >> 2] = planes; for (u32 i = 0; i < 16; i++) s->reg[(0x1740 >> 2) + i] = 0x42; TextureKind none[kTextures]; for (auto& k : none) k = { VK_IMAGE_VIEW_TYPE_2D }; std::span<const TextureKind, kTextures> kinds(none);
    PipeKey k; memset(&k, 0, sizeof k); k.vertex = vertex_key(*s); k.fragment = fragment_key(*s, kinds); k.formats[0] = VK_FORMAT_B8G8R8A8_UNORM; k.targets = 1; k.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; k.mask[0] = 15; k.blend[0] = (u8)blend; if (blend) k.factors = k.factors2 = 1 | 1 << 16;
    return pipe_of(k, *s, kinds, vertex_part(*s, k.vertex), fragment_part(*s, kinds, k.fragment));
}
static void end() { need(!validation_messages, "the validation layer has nothing to say"); device_stop(); printf("%d wrong\n", failed); fflush(stdout); TerminateProcess(GetCurrentProcess(), failed ? 1 : 0); }
int main(int n, char** a) {
    if (n < 3) return 2; const bool again = !strcmp(a[2], "again"), step = !strcmp(a[2], "step"), undrawn = !strcmp(a[2], "undrawn"), twice = !strcmp(a[2], "twice"); shader_store(a[1]); Settings set; set.window = false; set.vsync = false; set.check = true;
    if (!strncmp(a[2], "own", 3)) {
        static u32 asked = 0; const bool first = !strcmp(a[2], "own"), newer = !strcmp(a[2], "own_newer"), bad = !strcmp(a[2], "own_bad"); static bool good; good = !bad; own_programs = { [](const std::vector<std::string>&, std::vector<Program>& to, std::string& why) { asked++; for (auto& p : { vertex("MOV o0, v0; MOV o1, v3", 2), fragment("MOV R0, f1", 2) }) { Program q; if (bare_program(p[10], 0x8400, { p.begin() + 32, p.end() }, q)) to.push_back(q); } if (!good) why = "one is damaged"; return good; }, bad ? 9u : newer ? 8u : 7u };
        static State s{}; static tmx::rt::gpu::TextMemory none; s.memory = &none; chip_start(s, set); if (!device.device) return 2; need(soon([] { return pipe_stats.ready_after > 0; }), "the start's work is done"); need(asked == (first || newer || bad), first ? "the game's reader is asked, although there are no files to search" : newer ? "a reader with another number is asked again" : "the second time the kept list is enough");
        if (bad) need(soon([] { return store_has("pipelines"); }) && !store_has("programs_own9") && !pipes_ready(), "a reader that fails: nothing is kept as whole"); else need(store_has(newer ? "programs_own8" : "programs_own7"), "the list is kept"); if (device.libraries) { Pipe* p = draw(vertex("MOV o0, v0; MOV o1, v3", 2), fragment("MOV R0, f1", 2), 0); need(p && p->now && pipe_stats.late.load() == 0, "a program that only the game's reader knows does not wait"); } chip_stop(); if (bad) { std::string why; need(!pipes_prepare(2, [](u32, u32) { return true; }, &why) && why == "one is damaged" && !pipes_ready(), "the step says what is damaged"); } end(); return 0;
    }
    if (step) {
        if (n > 3) { std::vector<u32> w; need(stored("programs_met", w) && store("programs", w), "an earlier search had found them too"); }
        if (!device_start(set)) return 2; if (device.libraries && n == 3) need(pipes_ready(), "a start that prepared everything counts as the step"); std::string why; need(pipes_prepare(2, [](u32, u32) { return true; }, &why) && why.empty(), "the step works with opened programs alone"); need(pipes_ready(), "and is known as done afterwards");
        end(); return 0;
    }
    size_t kept = 0; if (twice) {
        std::vector<u32> w; need(stored("programs_met", w), "programs were kept"); auto all = unpack_programs(w); kept = all.size(); for (size_t i = 0; i < kept; i++) { all.push_back(Program(all[i])); Program made = all[i]; const u32 c = made.control(); memset(made.head, 0, sizeof made.head); made.head[10] = made.fragment; for (int b = 0; b < 4 && made.fragment; b++) made.head[24 + b] = (u8)(c >> (24 - b * 8)); all.push_back(made); } store("programs_met", pack_programs(all));      // also as a draw meets them, with a head made up
        const std::string game = std::string(a[1]) + "/game.bin"; if (FILE* o = fopen(game.c_str(), "wb")) { std::vector<u8> nothing(1 << 20); fwrite(nothing.data(), 1, nothing.size(), o); fclose(o); } pipes_files({ game }, {});
    }
    static State s{}; static tmx::rt::gpu::TextMemory none; s.memory = &none; chip_start(s, set); if (!device.device) return 2;
    const auto v = vertex("MOV o0, v0; MOV o1, v3", 2), turns = vertex("MOV o0, v0; MOV o1, v3; BRB 5=1 :after; MOV o1, v2; :after; MOV o7, v1", 2), f = fragment("MOV R0, f1", 2), f2 = fragment("MUL R0, f1, f1", 7), other = fragment("ADD R0, f1, f1", 3); auto late = [] { return pipe_stats.late.load(); };
    if (undrawn) { program_opened(v.data()); need(soon([] { return pipe_stats.taken == 1; }), "one program is opened, nothing is drawn"); chip_stop(); need(store_has("programs_met"), "it is kept"); end(); return 0; }
    if (twice) {
        need(soon([] { return pipe_stats.ready_after > 0; }), "the start's work is done"); need(!searches, "what is kept is not searched for in the game program"); if (device.libraries) { Pipe* p = draw(v, f2, 2); need(p && p->now && late() == 0, "a kept program in a new state does not wait"); }
        program_opened(fragment("MUL R0, f1, R0", 5).data()); need(soon([] { return pipe_stats.taken == 1; }), "one more is opened"); chip_stop(); std::vector<u32> w; const size_t now = stored("programs_met", w) ? unpack_programs(w).size() : 0; printf("    %zu kept, %zu now\n", kept, now); need(kept && now == kept + 1, "each is kept once"); end(); return 0;
    }
    if (!again) {
        for (u32 parameters : { 1u, 400u }) { Program p; const auto o = older(v, parameters); need(program_from(o.data(), p) && !p.fragment && p.text == std::vector<u8>(v.begin() + 32, v.end()), parameters == 1 ? "the older head is known" : "also with more parameters before the text than a program of the newer form is long"); }
        auto broken = v; broken[0] = 'X'; program_opened(broken.data()); auto odd = f; odd[9] = 8; program_opened(odd.data()); need(pipe_stats.opened == 0, "what is no program is not taken");
        for (int i = 0; i < 3; i++) for (auto* p : { &v, &f, &f2 }) program_opened(p->data()); need(pipe_stats.opened == 3, "three programs, opened three times each, count once each"); need(soon([] { return pipe_stats.taken == 3; }), "all three are new");
        if (!device.libraries) puts("this card has no general parts: a first draw waits here as it did"); else {
            need(soon([] { return pipe_stats.prepared >= 3; }), "their general parts are made without a draw"); u64 was = late(); Pipe* p = draw(v, f, 0); need(p && p->now && late() == was && pipe_stats.linked == 1, "the first draw of an opened program does not wait"); p = draw(v, f2, 0); need(p && p->now && late() == was, "nor does that of the other");
            program_opened(turns.data()); need(soon([] { return pipe_stats.prepared >= 4; }), "a program whose branches hang on register 0x1FF8 has general parts too"); Pipe* on = draw(turns, f, 0, 0x20), * off = draw(turns, f, 0, 0); need(on && off && on != off && on->now && off->now && late() == was, "neither way through it waits");
            const auto cut = vertex("MOV o0, v0; MOV o1, v3; MOV o5.y, v1.x", 2), halves = vertex("MOV o0, v0; MOV o1, v3; RCP o5.y, v1.x", 2), third = vertex("MOV o0, v0; MOV o1, v3; MOV o5.w, v1.x", 2); u64 made = pipe_stats.prepared; for (auto* x : { &cut, &halves }) program_opened(x->data()); need(soon([&] { return pipe_stats.prepared >= made + 4; }), "programs that write a distance to a user clip plane have parts with and without it");
            for (auto* x : { &cut, &halves }) { Pipe* none = draw(*x, f, 0), * below = draw(*x, f, 0, 0, 1), * above = draw(*x, f, 0, 0, 2); need(none && below && above && none != below && below != above && none->now && below->now && above->now && late() == was, x == &cut ? "a draw does not wait, whichever side of the plane it keeps" : "nor when the scalar half writes the distance"); }
            p = draw(v, f, 0, 0, 2); need(p && p->now && late() == was, "nor where the plane is on and the program writes no distance"); made = pipe_stats.prepared; program_opened(third.data()); need(soon([&] { return pipe_stats.prepared >= made + 1; }), "a third one is there"); p = draw(third, f, 0, 0, 0x100); need(p && p->now && late() == was + 1, "the third plane waits, as before"); was = late();
            p = draw(v, other, 0); need(p && p->now && late() == was + 1, "a program that was never opened waits, as before (the test can tell)"); need(soon([] { return pipe_stats.swapped >= 4; }), "the exact pipelines come later"); }
    } else {
        need(soon([] { return pipe_stats.ready_after > 0; }), "the start's work is done"); if (device.libraries) need(soon([] { return store_has("ready"); }), "and written down"); Pipe* p = draw(v, f, 0); need(p && p->now && p->now != p->linked && late() == 0, "what was drawn the last time is there exactly"); if (device.libraries) { p = draw(v, f2, 1); need(p && p->now && late() == 0, "an opened program in a new state does not wait"); }
    }
    chip_stop(); end(); return 0;
}
