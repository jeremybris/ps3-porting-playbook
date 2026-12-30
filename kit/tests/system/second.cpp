// Split-screen by a second copy of the program (second.h): what it is told, which half is whose, and that it can read what the first copy has installed but never write there
#include "test.h"
#include "hdr.h"
#include "input_second.h"
#include "second.h"
#include "window.h"
#include <filesystem>
#include <fstream>
static std::string of(const second::Variables& v, const char* n) { std::string r = "-"; int k = 0; for (auto& x : v) if (!_stricmp(x.first.c_str(), n)) r = x.second, k++; return k > 1 ? "twice" : r; }
static void told(Ppu&) {
    const second::Variables now{ { "PATH", "p" }, { "TMX_SAVES", "Saved Games" }, { "TMX_CONTENT", "c" }, { "tmx_user", "first" }, { "TMX_LOG", "l" }, { "TMX_SECONDS", "9" }, { "TMX_PRESS", "1:cross" }, { "TMX_FULLSCREEN", "1" }, { "RL_SESSION", "s" }, { "TMX_DISC", "D:/" }, { "TMX_RING", "ram" }, { "TMX_HIDDEN_WINDOW", "1" } };
    const auto v = second::variables(now, { { "TMX_RING", "x" } }, { { "TMX_FPS", "60" }, { "TMX_NO_BOX", "2" } }, "first", "logs/log.txt");
    for (const char* n : { "TMX_SAVES", "TMX_CONTENT", "TMX_SECONDS", "TMX_PRESS", "RL_SESSION" }) CHECK(of(v, n) == "-"); CHECK(of(v, "PATH") == "p" && of(v, "TMX_DISC") == "D:/" && of(v, "TMX_RING") == "ram" && of(v, "TMX_HIDDEN_WINDOW") == "1");
    CHECK(of(v, "TMX_USER") == "first/player2"); CHECK(of(v, "TMX_INSTALLED") == "first"); CHECK(of(v, "TMX_LOG") == "logs/log.txt"); CHECK(of(v, "TMX_FULLSCREEN") == "0"); CHECK(of(v, "TMX_FPS") == "60" && of(v, "TMX_NO_BOX") == "2"); CHECK(of(v, "TMX_SECOND").size() > 10);
}
static void halves(Ppu&) {
    RECT a, b; auto is = [](const RECT& r, long x0, long y0, long x1, long y1) { return r.left == x0 && r.top == y0 && r.right == x1 && r.bottom == y1; };
    second::part_of(second::LEFT_RIGHT, false, 1921, 1080, a); second::part_of(second::LEFT_RIGHT, true, 1921, 1080, b); CHECK(is(a, 0, 0, 960, 1080) && is(b, 960, 0, 1921, 1080)); second::part_of(second::TOP_BOTTOM, false, 1920, 1201, a); second::part_of(second::TOP_BOTTOM, true, 1920, 1201, b); CHECK(is(a, 0, 0, 1920, 600) && is(b, 0, 600, 1920, 1201));
    second::part_of(second::WHOLE, true, 800, 600, a); CHECK(is(a, 0, 0, 800, 600)); CHECK(!second::is() && second::step() == second::NOBODY); second::end(); CHECK(second::step() == second::NOBODY && gpu::window_part == 0);
}
// The variable is read once, so it stands here before the first file is looked for; no other test has a file with these names
[[maybe_unused]] static const bool set_ = [] { _putenv_s("TMX_INSTALLED", place("installed").c_str()); return true; }();
static void installed(Ppu& c) {
    namespace fs = std::filesystem; const std::string first = place("installed") + "/dev_hdd0/game/SECOND001/USRDIR", mine = paths.user + "/dev_hdd0/game/SECOND001/USRDIR"; std::error_code e; fs::remove_all(place("installed"), e); fs::remove_all(paths.user + "/dev_hdd0/game/SECOND001", e); fs::create_directories(first); std::ofstream(first + "/data", std::ios::binary) << "of the first"; fs::create_directories(place("installed") + "/dev_hdd0/home/00000001/savedata/SECOND001"); std::ofstream(place("installed") + "/dev_hdd0/home/00000001/savedata/SECOND001/save") << "x";
    auto whole = [](const std::string& n) { std::ifstream f(n, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); }; const u32 name = str("/dev_hdd0/game/SECOND001/USRDIR/data"), fd = mem(16), n = mem(16), b = mem(64);
    CHECK(!L(cellFsOpen, name, 0, fd, 0, 0)); CHECK(!L(cellFsRead, rd(fd), b, 64, n)); CHECK(ld64(g + n) == 12 && !memcmp(g + b, "of the first", 12)); L(cellFsClose, rd(fd)); CHECK(L(cellFsUnlink, name) != 0); CHECK(whole(first + "/data") == "of the first");
    CHECK(L(cellFsOpen, str("/dev_hdd0/home/00000001/savedata/SECOND001/save"), 0, fd, 0, 0) != 0);      // the saved games of the first one are not seen
    CHECK(!L(cellFsOpen, name, 1, fd, 0, 0)); memcpy(g + b, "MINE", 4); CHECK(!L(cellFsWrite, rd(fd), b, 4, n)); L(cellFsClose, rd(fd)); CHECK(whole(first + "/data") == "of the first"); CHECK(whole(mine + "/data") == "MINEhe first"); fs::remove_all(paths.user + "/dev_hdd0/game/SECOND001", e);
}
// The second copy shows the same HDR as the first one, which tells it again and again: as long as nothing was said it keeps its own
static void light(Ppu&) {
    static input::SecondShared s; memset((void*)&s, 0, sizeof s); auto& w = hdr::wish; const bool on = w.on; const float was[] = { w.scene, w.menus, w.peak, w.black }; const u32 look = w.look;
    w.on = true; w.scene = 333; second::hdr_take(s); CHECK(w.on && w.scene == 333);
    w.menus = 144; w.peak = 1500; w.black = 0.25f; w.look = 2; second::hdr_tell(s); w.on = false; w.scene = w.menus = w.peak = w.black = 1; w.look = 0; second::hdr_take(s); CHECK(w.on && w.scene == 333 && w.menus == 144); CHECK(w.peak == 1500 && w.black == 0.25f && w.look == 2);
    w.on = false; second::hdr_tell(s); w.on = true; second::hdr_take(s); CHECK(!w.on);
    w.on = on; w.scene = was[0]; w.menus = was[1]; w.peak = was[2]; w.black = was[3]; w.look = look;
}
static Test t1("secondtold", told), t2("secondhalves", halves), t3("secondfiles", installed), t4("secondlight", light);
