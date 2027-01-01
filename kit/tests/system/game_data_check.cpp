// The game's folder on the hard disk through a function of the game (cellGameDataCheckCreate, ...Create2)
#include "test.h"
#include "game_file.h"
static int first_answer;      // to the first call only, then `answer`
static struct Seen { u32 calls, fresh, free, attribute, level; std::string dir, usr, title, second, id, version; } seen; static int answer; static bool gives; static u32 room;
static u64 of_the_game(Ppu& c, u8* m) {                               // what a game does here: looks at the state, changes the parameters where they lie and hands them back
    u32 r = A(0), get = A(1), set = A(2), p = get + 0x860; seen = { seen.calls + 1, rd(get + 4), rd(get), rd(p + 0xA94), rd(p + 0xA98), string_at(get + 8), string_at(get + 0x427), string_at(p), string_at(p + 128 + 128 * 9), string_at(p + 0xA80), string_at(p + 0xA8C) };
    CHECK(!rd(r) && !rd(r + 12) && !rd(set)); st32(m + r, (u32)(first_answer ? first_answer : answer)); first_answer = 0; st32(m + r + 4, room);
    if (gives) { strcpy(text(m, p), "A made-up game"); strcpy(text(m, p + 128 + 128 * 9), "In language 9"); strcpy(text(m, p + 0xA80), "ABCD12345"); strcpy(text(m, p + 0xA8C), "01.00"); st32(m + p + 0xA98, 7); st32(m + set, p); } return 0;
}
static void game_data_check(Ppu& c) {
    Paths was = paths; paths.user = place("gd"); (void)system(("rmdir /s /q " + place("gd", true) + " 2>nul").c_str()); static u32 f = native_descriptor(of_the_game); u32 dir = str("ABCD12345"); seen = {}; answer = 1; gives = false; auto there = [&](const char* n) { return GetFileAttributesA((paths.user + "/dev_hdd0/game/ABCD12345" + n).c_str()) != INVALID_FILE_ATTRIBUTES; };
    CHECK(L(cellGameDataCheckCreate2, 0, dir, 0, f, 5) == 0); CHECK(seen.calls == 1 && seen.fresh == 1 && seen.free > 0 && seen.dir == "/dev_hdd0/game/ABCD12345" && seen.usr == "/dev_hdd0/game/ABCD12345/USRDIR" && seen.id.empty() && seen.title.empty()); CHECK(!there(""));      // only asked
    answer = 0; CHECK(L(cellGameDataCheckCreate, 0, dir, 0, f, 5) == 0xFFFFFFFF8002B604ull); CHECK(!there("/PARAM.SFO")); answer = -1; room = 100; gives = true; CHECK(L(cellGameDataCheckCreate, 0, dir, 0, f, 5) == 0xFFFFFFFF8002B601ull); CHECK(!there("/PARAM.SFO"));
    answer = 0; CHECK(!L(cellGameDataCheckCreate, 0, dir, 0, f, 5)); CHECK(seen.fresh == 1 && there("/PARAM.SFO") && there("/USRDIR")); u32 st = mem(64); CHECK(!L(cellFsStat, str("/dev_hdd0/game/ABCD12345/USRDIR"), st));
    answer = 1; gives = false; CHECK(L(cellGameDataCheckCreate2, 0, dir, 0, f, 5) == 0); CHECK(!seen.fresh && seen.title == "A made-up game" && seen.second == "In language 9" && seen.id == "ABCD12345" && seen.version == "01.00" && seen.level == 7 && !seen.attribute);      // what was written comes back
    { u32 kb = mem(4); CHECK(!L(cellGameDataGetSizeKB, kb)); const u32 was_kb = rd(kb); CHECK(was_kb >= 1 && was_kb < 10); FILE* x = fopen((paths.user + "/dev_hdd0/game/ABCD12345/USRDIR/data").c_str(), "wb"); CHECK(x); std::vector<char> z(5000); fwrite(z.data(), 1, z.size(), x); fclose(x); CHECK(!L(cellGameDataGetSizeKB, kb)); CHECK(rd(kb) == was_kb + 5); CHECK(L(cellGameDataGetSizeKB, 0) == 0xFFFFFFFF8002B604ull); }
    {   // the game calls its data broken: what it copied is deleted, what it made itself stays, and it is asked once more
        const Paths p = paths; paths.disc = place("gd_disc"); const std::string d = paths.disc + "/PS3_GAME/USRDIR"; for (size_t i = d.find('/'); i != std::string::npos; i = d.find('/', i + 1)) CreateDirectoryA(d.substr(0, i).c_str(), nullptr); CreateDirectoryA(d.c_str(), nullptr); auto make = [](const std::string& n) { FILE* x = fopen(n.c_str(), "wb"); CHECK(x); if (x) { fputs("whole", x); fclose(x); } }; make(d + "/data"); make(paths.user + "/dev_hdd0/game/ABCD12345/USRDIR/own");
        u32 k = seen.calls; answer = -3; CHECK(there("/USRDIR/data")); first_answer = -1; CHECK(L(cellGameDataCheckCreate2, 0, dir, 0, f, 5) == 0xFFFFFFFF8002B601ull); CHECK(seen.calls == k + 1 && there("/USRDIR/data") && there("/PARAM.SFO"));      // no room: nothing is deleted
        k = seen.calls; answer = -3; CHECK(L(cellHddGameCheck, 0, dir, 0, f, 5) == 0xFFFFFFFF8002B601ull); CHECK(seen.calls == k + 1 && there("/USRDIR/data"));      // another function: not touched
        {   // an update was installed there: not touched
            const std::string sfo = paths.user + "/dev_hdd0/game/ABCD12345/PARAM.SFO"; std::string b; if (FILE* x = fopen(sfo.c_str(), "rb")) { char z[4096]; b.assign(z, fread(z, 1, sizeof z, x)); fclose(x); } const std::string kept = b; const size_t at = b.find(std::string("VERSION\0", 8)); CHECK(at != b.npos); if (at != b.npos) b.replace(at, 7, "APP_VER"); auto put = [&](const std::string& s) { FILE* x = fopen(sfo.c_str(), "wb"); CHECK(x); if (x) { fwrite(s.data(), 1, s.size(), x); fclose(x); } };
            put(b); k = seen.calls; CHECK(L(cellGameDataCheckCreate2, 0, dir, 0, f, 5) == 0xFFFFFFFF8002B601ull); CHECK(seen.calls == k + 1 && there("/USRDIR/data")); put(kept);
        }
        make(d + "/long.66600"); make(paths.user + "/dev_hdd0/game/ABCD12345/USRDIR/long");      // in pieces on the disc
        k = seen.calls; first_answer = -3; answer = 0; gives = true; CHECK(!L(cellGameDataCheckCreate2, 0, dir, 0, f, 5)); CHECK(seen.calls == k + 2 && seen.fresh == 1 && seen.title.empty() && !there("/USRDIR/data") && !there("/USRDIR/long") && there("/USRDIR/own") && there("/PARAM.SFO"));
        k = seen.calls; answer = -3; gives = false; CHECK(L(cellGameDataCheckCreate2, 0, dir, 0, f, 5) == 0xFFFFFFFF8002B601ull); CHECK(seen.calls == k + 2 && there("/USRDIR/own"));      // still broken: said once, not for ever
        answer = 0; gives = true; CHECK(!L(cellGameDataCheckCreate2, 0, dir, 0, f, 5)); gives = false; make(paths.user + "/dev_hdd0/game/ABCD12345/USRDIR/data"); paths = p; paths.user = place("gd");
    }
    {   // what was copied from another copy of the disc is forgotten, so the folder counts as new
        GameFile& gf = const_cast<GameFile&>(game_file()); const GameFile kept = gf; gf.stand_ins = { { "PS3_GAME/USRDIR/data", "", 5001 } }; answer = 1; CHECK(!L(cellGameDataCheckCreate2, 0, dir, 0, f, 5)); CHECK(seen.fresh == 1 && !there("/PARAM.SFO") && !there("/USRDIR/data")); answer = 0; gives = true; CHECK(!L(cellGameDataCheckCreate2, 0, dir, 0, f, 5)); CHECK(there("/PARAM.SFO")); gives = false; gf = kept;
    }
    answer = 0; CHECK(!L(cellGameDataCheckCreate2, 0, dir, 0, f, 5)); { u32 n = seen.calls; answer = 1; CHECK(!L(cellHddGameCheck, 0, dir, 0, f, 5)); CHECK(seen.calls == n + 1 && !seen.fresh && seen.dir == "/dev_hdd0/game/ABCD12345" && seen.usr == "/dev_hdd0/game/ABCD12345/USRDIR"); answer = 0; } u32 before = seen.calls; CHECK(L(cellGameDataCheckCreate2, 0, str("../x"), 0, f, 5) == 0xFFFFFFFF8002B604ull); CHECK(L(cellGameDataCheckCreate2, 0, str(""), 0, f, 5) == 0xFFFFFFFF8002B604ull); CHECK(L(cellGameDataCheckCreate2, 0, dir, 0, 0, 5) == 0xFFFFFFFF8002B604ull); CHECK(seen.calls == before);
    CHECK(!L(cellGameDataCheck, 3, dir, 0)); u32 a = mem(128), b = mem(128); CHECK(!L(cellGameContentPermit, a, b)); CHECK(!strcmp(text(g, b), "/dev_hdd0/game/ABCD12345/USRDIR"));
    L(cellGameDataCheck, 1, 0, 0); L(cellGameContentPermit, a, b); paths = was;      // the newer functions see the same folder; the disc is asked for without one, and no address is read
}
static Test t1("gamedatacheck", game_data_check);
