// System calls 156 and 260 with a program that lies encrypted on the disc: the decrypted copy named in game.txt is opened instead
#include "test.h"
#include "game_file.h"
static void put(const std::string& n, const std::vector<u8>& d) { FILE* f = fopen(n.c_str(), "wb"); if (!f) stop("cannot write %s", n.c_str()); fwrite(d.data(), 1, d.size(), f); fclose(f); }
static void encrypted_spu(Ppu& c) {
    Paths was = paths; paths.disc = place("encspu"); CreateDirectoryA(paths.disc.c_str(), nullptr); std::vector<u8> e(0x100); auto w16 = [&](u32 at, u32 v) { e[at] = (u8)(v >> 8); e[at + 1] = (u8)v; }; auto w32 = [&](u32 at, u32 v) { w16(at, v >> 16); w16(at + 2, v & 0xFFFF); };
    memcpy(&e[0], "\x7F" "ELF\1\2\1", 7); w16(16, 2); w16(18, 23); w32(20, 1); w32(24, 0x90); w32(28, 0x34); w16(40, 0x34); w16(42, 0x20); w16(44, 1); w32(0x34, 1); w32(0x38, 0x80); w32(0x3C, 0x80); w32(0x40, 0x80); w32(0x44, 0x80); w32(0x48, 0x80); w32(0x4C, 5); w32(0x50, 0x80); for (u32 i = 0x80; i < 0x100; i++) e[i] = (u8)(i * 7);
    std::vector<u8> locked(0x180, 0x5A); memcpy(&locked[0], "SCE\0", 4); put(paths.disc + "/Small.self", locked); put(paths.disc + "/plain.elf", e); auto& data = const_cast<std::vector<GameFile::Plain>&>(game_file().data); const auto before = data; GameFile::Plain p; p.name = "small"; p.file = paths.disc + "/plain.elf"; p.place_of = "disc"; p.from = "Small.self"; data.push_back(p);
    const u32 image = mem(16), fd = mem(16), st = mem(64); auto right = [&] { const u32 s = rd(image + 8); return rd(image + 4) == 0x90 && rd(image + 12) >= 1 && rd(s) == 1 && rd(s + 4) == 0x80 && rd(s + 8) == 0x80 && !memcmp(g + rd(s + 16), &e[0x80], 0x80); };
    CHECK(!S(156, image, str("/dev_bdvd/SMALL.SELF"))); CHECK(right()); CHECK(!L(sys_spu_image_close, image));      // the name as a game writes it, in other letters than the disc
    CHECK(!L(cellFsOpen, str("/dev_bdvd/Small.self"), 0, fd, 0, 0)); const u32 f = rd(fd); CHECK(!S(260, image, f, 0)); CHECK(right()); CHECK(!L(cellFsFstat, f, st)); CHECK(ld64(g + st + 36) == 0x180); CHECK(!L(sys_spu_image_close, image)); CHECK(!L(cellFsClose, f));      // the game's own file stays open and is still the encrypted one
    CHECK(!L(cellFsOpen, str("/dev_bdvd/Small.self"), 0, fd, 0, 0)); CHECK(rd(fd) == f); CHECK(!L(cellFsOpen, str("/dev_bdvd/Small.self"), 0, fd, 0, 0)); CHECK(rd(fd) == f + 1); CHECK(!L(cellFsClose, f + 1)); CHECK(!L(cellFsClose, f)); data = before; paths = was;                      // nothing was left open: the same numbers again
}
static Test t1("encryptedspu", encrypted_spu);
