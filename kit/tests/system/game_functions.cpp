// What a game adds (game.h), with a made-up game: every function that the system layer asks is asked where it should be, and without it everything goes its ordinary way
#include "test.h"
#include "game.h"
static u32 flips, displays, waits_, looks; static bool lies_there; static std::string asked;
struct Without { GameFunctions was = game; Without() { game = {}; } ~Without() { game = was; } Without(const Without&) = delete; };      // no game at all while this lives
static void nothing_there(Ppu& c) {
    Without none; code_state().on[TEST] = 0; CHECK(!somebody_in_match()); std::wstring w; CHECK(host_path("/dev_bdvd/no_such_file", false, w) == OK && w.ends_with(L"/no_such_file")); u32 a = attr(1, 1), id = mem(16); CHECK(!S(128, id, a, 0, 32)); u32 q = rd(id); CHECK(S(130, q, 0, 5000) == ETIMEDOUT_); CHECK(!S(129, q, 0));
}
static void files_(Ppu&) {
    Without none; game.file = [](const std::string& guest, std::wstring& host) { asked = guest; if (guest.ends_with("/one")) host = L"another/one"; }; std::wstring w; CHECK(host_path("/dev_bdvd/one", false, w) == OK && w == L"another/one" && asked == "/dev_bdvd/one"); CHECK(host_path("/dev_bdvd/two", false, w) == OK && w != L"another/one");
    asked.clear(); CHECK(host_path("/dev_hdd0/game/X/one", true, w) == OK && asked.empty() && w != L"another/one");             // what is written goes where it belongs
}
// Pieces of ours in a file that the game reads, in memory only: at the front, over the edge of a read, and behind the end of the file, where a read gets longer by them; the file on the disk and the length that is told stay
static void pieces_(Ppu& c) {
    Without none; const u32 name = mem(64), fd = mem(8), n = mem(8), b = mem(256), st = mem(64); strcpy((char*)g + name, "/dev_hdd0/pieces.bin"); for (u32 i = 0; i < 100; i++) g[b + i] = (u8)i; CHECK(!S(801, name, 0102 | 01000, fd, 0, 0, 0)); CHECK(!S(803, rd(fd), b, 100, n)); CHECK(!S(804, rd(fd)));
    static const std::vector<Piece> ours{ { 10, { 200, 201, 202, 203 } }, { 100, { 210, 211 } }, { 102, { 212, 213, 214 } }, { 300, { 250 } } }; static int times; times = 0; game.pieces = [](const std::string& guest) { times++; return guest == "/dev_hdd0/pieces.bin" ? &ours : nullptr; };
    auto read = [&](u64 at, u64 size) { memset(g + b, 0xEE, 256); CHECK(!S(818, rd(fd), at, 0, n)); CHECK(!S(802, rd(fd), b, size, n)); return ld64(g + n); };
    CHECK(!S(801, name, 0, fd, 0, 0, 0)); CHECK(times == 1); CHECK(read(0, 20) == 20); for (u32 i = 0; i < 20; i++) CHECK(g[b + i] == (i >= 10 && i < 14 ? 190 + i : i)); CHECK(g[b + 20] == 0xEE);
    CHECK(read(12, 4) == 4 && g[b] == 202 && g[b + 1] == 203 && g[b + 2] == 14); CHECK(read(8, 3) == 3 && g[b + 2] == 200 && g[b + 3] == 0xEE);
    CHECK(read(98, 50) == 7); for (u32 i = 0; i < 7; i++) CHECK(g[b + i] == (i < 2 ? 98 + i : 208 + i)); CHECK(g[b + 7] == 0xEE); CHECK(read(100, 1) == 1 && g[b] == 210); CHECK(read(101, 9) == 4 && g[b] == 211 && g[b + 3] == 214); CHECK(read(105, 9) == 0); CHECK(read(290, 20) == 0); CHECK(read(300, 5) == 1 && g[b] == 250);
    CHECK(!S(809, rd(fd), st)); CHECK(ld64(g + st + 36) == 100); CHECK(!S(804, rd(fd))); CHECK(!S(801, name, 02, fd, 0, 0, 0)); CHECK(times == 1 && read(8, 4) == 4 && g[b + 2] == 10); CHECK(!S(804, rd(fd)));      // a file that is written has none
    game.pieces = nullptr; CHECK(!S(801, name, 0, fd, 0, 0, 0)); CHECK(read(0, 200) == 100 && g[b + 10] == 10); CHECK(!S(804, rd(fd)));
}
static void jobs_(Ppu& c) {                                           // a wait without a limit that the game knows is looked at again and again, any other is not
    Without none; u32 a = attr(1, 1), id = mem(16); CHECK(!S(128, id, a, 0, 32)); u32 q = rd(id); waits_ = looks = 0; lies_there = false;
    game.waits_for_job = [](const Ppu& c) { waits_++; return (u32)c.lr == 0x1234; }; game.job_left_behind = [](Ppu&, u8*) { looks++; return looks >= 5; };
    std::atomic<int> back{ 0 }; u64 got[4]{}, result = 1; Thread* t = thread_create("waits", 0, 0, 1000, 0x4000, true, [&](Thread& y) { Ppu& c = y.cpu; c.lr = 0x1234; result = S(130, q, 0, 0); for (int i = 0; i < 4; i++) got[i] = y.cpu.r[4 + i]; back = 1; }); u32 tid = t->id; thread_start(t);
    u64 from = micros(); while (!back && micros() - from < 3000000) Sleep(1); CHECK(back && !result && looks == 5 && waits_ == 1); for (u64 x : got) CHECK(!x); CHECK(!S(44, tid, 0));      // an empty event ends it
    c.lr = 0x1238; CHECK(S(130, q, 0, 5000) == ETIMEDOUT_); CHECK(looks == 5); c.lr = 0x1234; CHECK(S(130, q, 0, 5000) == ETIMEDOUT_); CHECK(looks == 5); CHECK(!S(129, q, 0));                 // a wait with a limit is never one of them
}
static void code(Ppu& c) {
    Without none; static u32 at_; game.code_hook = [](Ppu& c, u8*, u32 at) { at_ = at; c.r[3] = 7; return true; }; code_hook(c, g, 0x4444); CHECK(at_ == 0x4444 && c.r[3] == 7);
    game.in_match = [](u32 p) { return p == 6; }; CHECK(somebody_in_match()); game.in_match = [](u32 p) { return p > 6; }; CHECK(!somebody_in_match());
}
static Test t1("gamenone", nothing_there), t2("gamefile", files_), t5("gamepieces", pieces_), t3("gamejobs", jobs_), t4("gamecode", code);
