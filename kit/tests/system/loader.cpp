// The loader (loader.cpp) with made-up programs: one with the block of process parameters, one whose header for it is empty
#include "test.h"
static std::string made(bool block) {                                 // two segments, storage for threads, the parameters
    std::vector<u8> d(0x400); auto head = [&](u32 k, u32 kind, u64 from, u64 va, u64 fs, u64 ms) { u8* p = &d[64 + 56 * k]; st32(p, kind); st64(p + 8, from); st64(p + 16, va); st64(p + 32, fs); st64(p + 40, ms); };
    memcpy(&d[0], "\x7F" "ELF", 4); st64(&d[32], 64); st16(&d[56], 5); head(0, 1, 0x200, 0x0E000000, 0x100, 0x100); head(1, 1, 0x300, 0x0E100000, 0x10, 0x20000); head(2, 1, 0, 0, 0, 0); head(3, 7, 0x300, 0x0E100000, 8, 0x1F0); head(4, 0x60000001, block ? 0x280 : 0, block ? 0x0E000080 : 0, block ? 0x20 : 0, block ? 0x20 : 0);
    for (u32 i = 0; i < 0x110; i++) d[0x200 + i] = (u8)(i * 7 + 1); st32(&d[0x280], 0x20); st32(&d[0x28C], 0x00150002); std::string n = place(block ? "with.elf" : "without.elf"); FILE* f = fopen(n.c_str(), "wb"); if (!f) stop("cannot write %s", n.c_str()); fwrite(d.data(), 1, d.size(), f); fclose(f); return n;
}
static void loader(Ppu& c) {
    for (bool block : { true, false }) {
        Layout l{ 1, 2, 3, 4 }; load_program(made(block).c_str(), &l); CHECK(l.tls_image == 0x0E100000 && l.tls_file == 8 && l.tls_memory == 0x1F0); CHECK(l.sdk == (block ? 0x00150002 : ~0u)); CHECK(g[0x0E000005] == 36 && g[0x0E100002] == (u8)(0x102 * 7 + 1)); CHECK(!g[0x0E100010] && !g[0x0E11FFFF]);
        u32 was = sdk_version, p = mem(16); sdk_version = l.sdk; CHECK(!S(25, 1, p)); CHECK(rd(p) == l.sdk); sdk_version = was;       // what the program and Sony's library hear
    }
    load_program(made(false).c_str(), nullptr); CHECK(g[0x0E000005] == 36);                                                          // a library
}
// One library takes two variables of another that stands behind it in the list
namespace tmx::rt { void join_variables(const std::vector<std::pair<std::string, std::string>>& libraries); }
static void library_variables(Ppu& c) {
    (void)c; const u32 p = mem(16); memset(g + p, 0xEE, 16); auto write = [](const std::string& n, const char* form, auto... x) { FILE* f = fopen((n + ".variables").c_str(), "w"); if (!f) stop("cannot write %s", n.c_str()); fprintf(f, form, x...); fclose(f); };
    const std::string takes = place("takes"), gives = place("gives"), none = place("no_variables"); write(takes, "takes libA 11223344 %X 0\ntakes libA 55667788 %X 1C\n", p, p + 8); write(gives, "gives libA 11223344 E100010\ngives libA 55667788 E100020\ngives libB 11223344 E200000\n"); remove((none + ".variables").c_str());
    join_variables({ { "takes", takes }, { "none", none }, { "gives", gives } }); CHECK(rd(p) == 0x0E100010 && rd(p + 8) == 0x0E10003C); CHECK(rd(p + 4) == 0xEEEEEEEE && rd(p + 12) == 0xEEEEEEEE);
}
static Test t1("loader", loader), t2("libvariables", library_variables);
