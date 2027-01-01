// A game of the PlayStation Store, which lies on the hard disk as a whole (GameFile::on_hard_disk): its folder is game/disc, and there is no disc
#include "test.h"
#include "game_file.h"
static void put_sfo(const std::string& at, const char* id, u32 level) {      // { PARENTAL_LEVEL, TITLE_ID }
    std::string keys("PARENTAL_LEVEL\0TITLE_ID", 24), data((const char*)&level, 4); keys.resize(28); data += id; data.resize(20); u32 h[5] = { 0x46535000, 0x101, 52, 80, 2 }, e[8] = { 0x04040000, 4, 4, 0, 0x0204000F, (u32)strlen(id) + 1, 16, 4 };
    FILE* f = fopen(at.c_str(), "wb"); if (!f) stop("cannot write %s", at.c_str()); fwrite(h, 4, 5, f); fwrite(e, 4, 8, f); fwrite(keys.data(), 1, keys.size(), f); fwrite(data.data(), 1, data.size(), f); fclose(f);
}
static void store_game(Ppu& c) {
    GameFile& gf = const_cast<GameFile&>(game_file()); const GameFile kept = gf; const Paths was = paths; paths.disc = place("storegame"); paths.user = place("storeuser"); for (const char* n : { "storegame", "storeuser" }) (void)system(("rmdir /s /q " + place(n, true) + " 2>nul").c_str());
    for (const std::string& d : { paths.disc, paths.disc + "/USRDIR", paths.user }) CreateDirectoryA(d.c_str(), nullptr); auto put = [](const std::string& n, const char* s) { FILE* f = fopen(n.c_str(), "wb"); if (!f) stop("cannot write %s", n.c_str()); fputs(s, f); fclose(f); }; put_sfo(paths.disc + "/PARAM.SFO", "ABCD12345", 9); put(paths.disc + "/USRDIR/a.bin", "of the game"); put(paths.disc + "/USRDIR/other.bin", "other");
    const std::string id = gf.title_id, top = "/dev_hdd0/game/" + id; gf.programs[0].place_of = "disc"; gf.programs[0].start = top + "/USRDIR/EBOOT.BIN"; gf.has_update = false; gf.stand_ins = { { "USRDIR/gone.bin", "USRDIR/other.bin", 0 } }; CHECK(gf.on_hard_disk());
    const u32 st = mem(64), fd = mem(8), n = mem(8), at = mem(64), kind = mem(4), what = mem(4), dir = mem(32), room = mem(32); auto words = [&](const std::string& p) -> std::string { if (L(cellFsOpen, str(p.c_str()), 0, fd, 0, 0)) return "none"; CHECK(!L(cellFsRead, rd(fd), at, 60, n)); std::string s((const char*)g + at, (size_t)ld64(g + n)); CHECK(!L(cellFsClose, rd(fd))); return s; };
    CHECK(words(top + "/USRDIR/a.bin") == "of the game"); CHECK(words(top + "/USRDIR/gone.bin") == "other"); CHECK(words("/dev_bdvd/USRDIR/a.bin") == "none" && words("/dev_bdvd/PS3_GAME/USRDIR/a.bin") == "none"); CHECK(L(cellFsStat, str("/dev_bdvd"), st) != 0);
    CreateDirectoryA((paths.user + "/dev_hdd0").c_str(), nullptr); CreateDirectoryA((paths.user + "/dev_hdd0/game").c_str(), nullptr); CreateDirectoryA((paths.user + top).c_str(), nullptr); CreateDirectoryA((paths.user + top + "/USRDIR").c_str(), nullptr); put(paths.user + top + "/USRDIR/dlc.bin", "dlc"); put(paths.user + top + "/USRDIR/a.bin", "newer"); CHECK(words(top + "/USRDIR/dlc.bin") == "dlc"); CHECK(words(top + "/USRDIR/a.bin") == "newer");      // what was installed later lies with the player's things and goes before
    memset(g + dir, 0xEE, 32); CHECK(!L(cellGameBootCheck, kind, what, room, dir)); CHECK(rd(kind) == 2 && !rd(what) && string_at(dir) == id); st32(g + kind, 9); memset(g + dir, 0xEE, 32); CHECK(!L(cellGameGetBootGameInfo, kind, dir, what)); CHECK(rd(kind) == 2 && string_at(dir) == id);
    CHECK(L(cellDiscGameGetBootDiscInfo, at) == 0xFFFFFFFF8002BD02ull); gf = kept; paths = was;
}
static Test t1("storegame", store_game);
