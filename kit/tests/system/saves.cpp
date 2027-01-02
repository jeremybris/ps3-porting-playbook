// Saved games, users, trophies and system dialogs. The callbacks here do what the game's own do (saves: 183678, 183910, 1841F8, 183F44, 184528; trophies: 1AE748).
#include "test.h"
#include "dialogs.h"
#include "game_file.h"
#include "window.h"
#include <filesystem>
#include <fstream>
#include <thread>
namespace fs = std::filesystem;

// ---- a user folder for this run only
struct Home {
    std::string before = paths.user, d0 = paths.disc, u0 = paths.update; fs::path dir;
    Home() { const char* o = getenv("TMX_TEST_OUT"); dir = fs::path(o ? o : "build/tests/system") / ("saves_" + std::to_string(GetCurrentProcessId())); fs::remove_all(dir); fs::create_directories(dir); paths.user = dir.generic_string(); }
    ~Home() { paths.user = before; paths.disc = d0; paths.update = u0; std::error_code e; fs::remove_all(dir, e); }
    fs::path save(const char* n = "TEST-FIXED-") { return dir / "dev_hdd0/home/00000001/savedata" / n; }
};
static std::string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
static void spill(const fs::path& p, const std::string& s) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary) << s; }
static std::vector<u32> events; static u64 on_event(Ppu& c, u8*) { events.push_back(A(0)); return 0; }
static void pump(Ppu& c) { for (int i = 0; i < 3; i++) { L(cellSysutilCheckCallback); } }
static bool pump_until(Ppu& c, std::function<bool()> f, u32 ms = 3000) { for (u32 i = 0; i < ms / 5; i++) { pump(c); if (f()) return true; Sleep(5); } return false; }
static void listen(Ppu& c) { pump(c); events.clear(); L(cellSysutilRegisterCallback, 0, native_descriptor(on_event), 0); }
static bool saw(u32 e) { return std::count(events.begin(), events.end(), e) == 1; }

// ---- a game that saves
struct Step { u32 op, kind; std::string name; u32 offset, size, space; std::string data; };
static struct { std::vector<Step> steps; u32 at = 0, room = 0, moved[16] = {}, files = 0, stats = 0, fresh = 0, count = 0, listed = 0, kb = 0, again = 0, user = 0; s32 stat_result = 0, end = 1, file_result = 0, need = 0; bool param = true, icon = false; std::string title = "Twisted", list = "1", seen_title, seen_list, seen_dir, names, pick = "TEST-FIXED-", dirs, fail; u32 option = 0, wait = 0; } G;
static u32 buffer, param_at, listing;
static u64 stat_back(Ppu& c, u8* m) {
    u32 r = A(0), a = A(1), s = A(2); G.stats++; if (rd(r) || rd(r + 4) || rd(r + 8) || rd(r + 12) || rd(s) || rd(s + 4) || rd(s + 8)) G.fail += "stat not zero "; G.user = rd(r + 16); G.fresh = rd(a + 4); G.count = rd(a + 1628); G.listed = rd(a + 1632); G.kb = rd(a + 1620); G.seen_title = string_at(a + 64); G.seen_list = string_at(a + 1352, 8); G.seen_dir = string_at(a + 32, 32);
    if (!rd(a)) G.fail += "no free space "; if (rd(a + 1624) != 35 || rd(a + 1616)) G.fail += "size or binding "; G.names.clear(); for (u32 i = 0; i < G.listed; i++) { u32 e = rd(a + 1636) + 56 * i; G.names += string_at(e + 40, 13) + ":" + std::to_string(rd(e)) + ":" + std::to_string(ld64(m + e + 8)) + " "; if (!ld64(m + e + 24)) G.fail += "no time "; }
    if (G.param) { u32 p = a + 64; strcpy(text(m, p), G.title.c_str()); strcpy(text(m, p + 128), "Story"); strcpy(text(m, p + 256), "Level 1"); st32(m + p + 1280, 0); memset(m + p + 1288, 0, 8); memcpy(m + p + 1288, G.list.data(), std::min<size_t>(G.list.size(), 8)); st32(m + s, p); param_at = p; } st32(m + s + 4, G.again);
    st32(m + r, G.stat_result); st32(m + r + 8, G.need); if (G.wait) Sleep(G.wait); return 0;
}
static u64 file_back(Ppu& c, u8* m) {
    u32 r = A(0), get = A(1), s = A(2); if (rd(r) || rd(r + 4) || rd(r + 8) || rd(r + 12) || (!G.at && (rd(get) || rd(s + 32) || rd(s + 36)))) G.fail += "file not zero "; if (G.at) G.moved[G.at - 1] = rd(get); G.files++;
    if (G.at == G.steps.size()) { st32(m + r, G.end); return 0; }                  // as the game does: says "last" and leaves the previous job in place
    Step& x = G.steps[G.at++]; st32(m + s, x.op); st32(m + s + 8, x.kind); st32(m + s + 28, x.kind < 2 ? str(x.name.c_str()) : 0); st32(m + s + 32, x.offset); st32(m + s + 36, x.size); st32(m + s + 40, x.space); st32(m + s + 44, buffer); if (!x.data.empty()) memcpy(m + buffer, x.data.data(), x.data.size()); st32(m + r, G.file_result); st32(m + r + 4, 50); return 0;
}
static u64 fixed_back(Ppu& c, u8* m) { u32 r = A(0), a = A(1), s = A(2); G.dirs = std::to_string(rd(a)) + ":"; for (u32 i = 0; i < rd(a + 4); i++) G.dirs += string_at(rd(a + 8) + 48 * i, 32) + "," + string_at(rd(a + 8) + 48 * i + 32, 8) + " "; st32(m + s, str(G.pick.c_str())); st32(m + s + 4, 0); st32(m + s + 8, G.option); st32(m + r, 0); return 0; }
static u32 set_buffer(u32 dirs, u32 files, u32 size) { static u32 b = mem(40), d = mem(4096); memset(g + b, 0, 40); st32(g + b, dirs); st32(g + b + 4, files); st32(g + b + 32, size); st32(g + b + 36, d); listing = d; return b; }
static void again() { std::vector<Step> s; s.swap(G.steps); G = {}; G.steps = s; if (!buffer) buffer = mem(0x10000); }
static u64 automatic(Ppu& c, bool save, const char* dir = "TEST-FIXED-", u32 errors = 0) {
    again(); static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back); u32 b = set_buffer(0xCDCDCDCD, 2, 112);   // the game leaves the first word as it was
    u64 r = save ? L(cellSaveDataAutoSave2, 0, str(dir), errors, b, st, fi, ~0u, 0x1234) : L(cellSaveDataAutoLoad2, 0, str(dir), errors, b, st, fi, ~0u, 0x1234); CHECK(G.fail.empty()); if (!G.fail.empty()) printf("  %s\n", G.fail.c_str()); return r;
}
// the settings of G that again() clears are given through this
template <class F> static u64 with(Ppu& c, bool save, F f, const char* dir = "TEST-FIXED-", u32 files = 2, u32 errors = 0) { static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back); again(); f(); return save ? L(cellSaveDataAutoSave2, 0, str(dir), errors, set_buffer(0, files, 56 * files), st, fi, ~0u, 0x1234) : L(cellSaveDataAutoLoad2, 0, str(dir), errors, set_buffer(0, files, 56 * files), st, fi, ~0u, 0x1234); }
static const std::string kData(0x8000, 'D'), kIcon(3000, 'I');
static u64 save_game(Ppu& c, const std::string& d = kData) { G.steps = { { 1, 2, "", 0, 3000, 3000, kIcon }, { 1, 0, "SYS-DATA", 0, (u32)d.size(), 0x8000, d } }; return automatic(c, true); }
static u64 load_game(Ppu& c, std::string* d = nullptr) { G.steps = { { 0, 0, "SYS-DATA", 0, 0x8000, 0x8000, "" } }; again(); memset(g + (buffer ? buffer : 0), 0, buffer ? 0x8000 : 0); G.param = false; static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back); u64 r = L(cellSaveDataAutoLoad2, 0, str("TEST-FIXED-"), 0, set_buffer(0xCDCDCDCD, 2, 112), st, fi, ~0u, 0); if (d) *d = std::string(text(g, buffer), G.moved[0]); return r; }
static u32 le(const std::string& s, size_t i) { u32 x = 0; if (i + 4 <= s.size()) memcpy(&x, &s[i], 4); return x; }

static void t_savegame(Ppu& c) {
    Home h; CHECK(save_game(c) == 0); CHECK(G.fresh == 1 && G.count == 0 && G.listed == 0 && G.kb == 0 && G.stats == 1 && G.files == 3 && G.moved[0] == 3000 && G.moved[1] == 0x8000 && G.user == 0x1234 && G.seen_dir == "TEST-FIXED-");
    CHECK(slurp(h.save() / "SYS-DATA") == kData && slurp(h.save() / "ICON0.PNG") == kIcon); CHECK(!fs::exists(h.save("TEST-FIXED-~new")) && !fs::exists(h.save("TEST-FIXED-~old")));
    std::string sfo = slurp(h.save() / "PARAM.SFO"); u32 keys = le(sfo, 8), data = le(sfo, 12), n = le(sfo, 16); CHECK(sfo.substr(0, 4) == std::string("\0PSF", 4) && le(sfo, 4) == 0x101 && !(data & 3) && keys == 20 + 16 * n); std::string last, all; std::map<std::string, std::string> v; std::map<std::string, u32> room;
    for (u32 i = 0; i < n; i++) { u32 e = 20 + 16 * i; std::string k = sfo.c_str() + keys + (le(sfo, e) & 0xFFFF); CHECK(k > last); last = k; v[k] = sfo.substr(data + le(sfo, e + 12), le(sfo, e + 4)); room[k] = le(sfo, e + 8); }
    CHECK(v["TITLE"] == std::string("Twisted\0", 8) && v["SUB_TITLE"] == std::string("Story\0", 6) && v["DETAIL"] == std::string("Level 1\0", 8) && v["CATEGORY"] == std::string("SD\0", 3) && v["SAVEDATA_DIRECTORY"] == std::string("TEST-FIXED-\0", 12) && v["SAVEDATA_LIST_PARAM"] == std::string("1\0", 2) && v["ATTRIBUTE"] == std::string(4, '\0'));
    CHECK(room["TITLE"] == 128 && room["SUB_TITLE"] == 128 && room["DETAIL"] == 1024 && room["PARAMS"] == 1024 && room["ACCOUNT_ID"] == 16 && room["SAVEDATA_LIST_PARAM"] == 8 && v.count("*SYS-DATA") && !v.count("*ICON0.PNG"));
    std::string d; CHECK(load_game(c, &d) == 0 && d == kData && G.files == 2); CHECK(!G.fresh && G.count == 2 && G.listed == 2 && G.names == "ICON0.PNG:2:3000 SYS-DATA:0:32768 " && G.kb == 3 + 32 + 35 && G.seen_title == "Twisted" && G.seen_list == "1");
    CHECK(save_game(c, std::string(100, 'x')) == 0 && !G.fresh); CHECK(slurp(h.save() / "SYS-DATA") == std::string(100, 'x') && !fs::exists(h.save("TEST-FIXED-~old"))); CHECK(load_game(c, &d) == 0 && d.size() == 100);
    auto when = fs::last_write_time(h.save()); Sleep(30); CHECK(load_game(c) == 0 && fs::last_write_time(h.save()) == when);   // loading writes nothing
}
static void t_savecases(Ppu& c) {
    Home h; std::string d; auto none = [] {};
    G.steps = {}; CHECK(with(c, false, [] { G.param = false; G.stat_result = -4; }) == 0xFFFFFFFF8002B401ull && G.fresh == 1 && G.files == 0);   // nothing saved yet: the game says so itself
    CHECK(with(c, false, [] { G.param = false; }) == 0 && G.fresh == 1 && !fs::exists(h.save())); G.steps = {}; CHECK(with(c, true, [] { G.param = false; }) == 0xFFFFFFFF8002B404ull);   // a new save needs its titles
    CHECK(save_game(c) == 0); std::string before = slurp(h.save() / "PARAM.SFO");
    for (s32 r : { -1, -2, -3, -4, -5 }) CHECK(with(c, true, [&] { G.stat_result = r; G.title = "Other"; G.need = -500; }) == 0xFFFFFFFF8002B401ull && slurp(h.save() / "PARAM.SFO") == before && !G.files); CHECK(with(c, true, [&] { G.stat_result = 2; }) == 0xFFFFFFFF8002B404ull);
    G.steps = { { 1, 0, "SYS-DATA", 0, 4, 4, "evil" } }; CHECK(with(c, true, [] { G.end = -2; }) == 0xFFFFFFFF8002B401ull); CHECK(slurp(h.save() / "SYS-DATA") == kData);   // stopped after the first file: all stays as it was
    CHECK(with(c, true, [] { G.file_result = 1; }) == 0 && slurp(h.save() / "SYS-DATA") == kData);                                       // "last" does not carry out the job
    G.steps = {}; CHECK(with(c, true, [] { G.stat_result = 1; G.title = "Named"; }) == 0 && G.files == 0); CHECK(load_game(c) == 0 && G.seen_title == "Named");   // ended after the titles
    G.steps = { { 0, 1, "OTHER", 0, 4, 4, "" } }; CHECK(with(c, false, none) == 0xFFFFFFFF8002B407ull); G.steps = { { 2, 1, "OTHER", 0, 0, 0, "" } }; CHECK(with(c, true, none) == 0xFFFFFFFF8002B407ull);
    G.steps = { { 0, 0, "SYS-DATA", 0x8000, 4, 4, "" } }; CHECK(with(c, false, none) == 0xFFFFFFFF8002B407ull); G.steps = { { 0, 0, "SYS-DATA", 0, 0x8000, 100, "" } }; CHECK(with(c, false, none) == 0xFFFFFFFF8002B404ull);
    for (const char* n : { "../X", "a", "PARAM.SFO", "TOOLONGNAME", "X.LONG", "" }) { G.steps = { { 1, 1, n, 0, 1, 1, "x" } }; CHECK(with(c, true, none) == 0xFFFFFFFF8002B404ull); }
    G.steps = {}; for (const char* n : { "../TEST", "", "test", "THIS-NAME-IS-LONGER-THAN-31-CHARS" }) CHECK(with(c, true, none, n) == 0xFFFFFFFF8002B404ull); CHECK(with(c, true, [] { G.list = "b*d"; }) == 0xFFFFFFFF8002B404ull);
    spill(h.save() / "PARAM.SFO", before.substr(0, 60)); G.steps = {}; CHECK(with(c, false, none) == 0xFFFFFFFF8002B406ull && G.stats == 0); CHECK(save_game(c) == 0 && G.fresh == 1 && load_game(c, &d) == 0 && d == kData); CHECK(slurp(h.save("TEST-FIXED-~kept1") / "PARAM.SFO") == before.substr(0, 60) && slurp(h.save("TEST-FIXED-~kept1") / "SYS-DATA") == kData);   // damaged: said when loading, a new one by saving, and the damaged one is kept
    u64 t0 = micros(); G.steps = {}; CHECK(with(c, true, [] { G.stat_result = -1; G.need = -500; }, "TEST-FIXED-", 2, 1) == 0xFFFFFFFF8002B401ull); CHECK(micros() - t0 > 300000);   // errors shown: the game waits for the player
    t0 = micros(); CHECK(with(c, true, [] { G.stat_result = -1; G.need = -500; }, "TEST-FIXED-", 2, 2) == 0xFFFFFFFF8002B401ull); CHECK(micros() - t0 < 200000);   // 2: not the same one again
}
static void t_saveparts(Ppu& c) {
    Home h; auto none = [] {}; G.steps = { { 1, 1, "A.BIN", 0, 10, 10, "0123456789" }, { 1, 3, "", 0, 4, 4, "PAMF" }, { 3, 1, "A.BIN", 8, 4, 4, "abcd" }, { 3, 1, "A.BIN", 2, 2, 2, "xy" }, { 0, 1, "A.BIN", 6, 50, 50, "" } }; CHECK(with(c, true, none) == 0);
    CHECK(slurp(h.save() / "A.BIN") == "01xy4567abcd" && slurp(h.save() / "ICON1.PAM") == "PAMF" && G.moved[2] == 4 && G.moved[4] == 6 && !memcmp(g + buffer, "67abcd", 6));
    G.steps = { { 1, 0, "B.BIN", 0, 1, 1, "b" } }; CHECK(with(c, true, none, "TEST-FIXED-", 1) == 0 && G.count == 2 && G.listed == 1); for (size_t k : { 8, 12 }) CHECK(!(le(slurp(h.save() / "PARAM.SFO"), k) & 3)); spill(h.save() / "desktop file.txt", "?"); G.steps = {}; CHECK(with(c, false, [] { G.param = false; }, "TEST-FIXED-", 4) == 0 && G.count == 3 && G.names == "A.BIN:1:12 B.BIN:0:1 ICON1.PAM:3:4 ");
    G.steps = { { 2, 1, "A.BIN", 0, 0, 0, "" } }; CHECK(with(c, true, none) == 0 && !fs::exists(h.save() / "A.BIN") && fs::exists(h.save() / "B.BIN")); G.steps = {}; CHECK(with(c, true, [] { G.again = 2; }) == 0 && !fs::exists(h.save() / "B.BIN") && fs::exists(h.save() / "PARAM.SFO")); CHECK(with(c, true, [] { G.again = 0x10003; }) == 0);
    CHECK(with(c, true, [] { G.param = false; G.again = 2; }) == 0xFFFFFFFF8002B404ull);
}
namespace tmx::rt { bool save_is_link(DWORD attributes, DWORD tag); } using tmx::rt::save_is_link;
static void t_savecrash(Ppu& c) {
    CHECK(save_is_link(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, IO_REPARSE_TAG_MOUNT_POINT) && save_is_link(FILE_ATTRIBUTE_REPARSE_POINT, IO_REPARSE_TAG_SYMLINK) && !save_is_link(FILE_ATTRIBUTE_DIRECTORY, 0)); for (DWORD tag : { 0x9000001Au, 0x9000701Au }) CHECK(!save_is_link(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, tag));      // OneDrive: a folder like any other
    Home h; std::string d; auto put = [&](const char* suffix, bool whole, const std::string& x) { fs::path p = h.save((std::string("TEST-FIXED-") + suffix).c_str()); fs::remove_all(p); fs::create_directories(p); if (whole) fs::copy_file(h.dir / "sfo", p / "PARAM.SFO"); spill(p / "SYS-DATA", x); };
    CHECK(save_game(c) == 0); fs::copy_file(h.save() / "PARAM.SFO", h.dir / "sfo"); auto alone = [&] { return fs::exists(h.save()) && !fs::exists(h.save("TEST-FIXED-~new")) && !fs::exists(h.save("TEST-FIXED-~old")); };
    {   // the folder of the saved game is a link to another place: what lies there is not emptied when a new state takes over
        fs::path out = fs::absolute(h.dir / "elsewhere"), at = fs::absolute(h.save()); fs::rename(at, out); at.make_preferred(); out.make_preferred(); CHECK(!_wsystem((L"mklink /J \"" + at.wstring() + L"\" \"" + out.wstring() + L"\" >nul").c_str())); CHECK(save_game(c, std::string(100, 'y')) == 0);
        CHECK(slurp(out / "SYS-DATA") == kData && fs::exists(out / "PARAM.SFO")); CHECK(load_game(c, &d) == 0 && d == std::string(100, 'y') && alone()); fs::remove_all(at); fs::rename(out, at); }
    put("~new", false, "half"); CHECK(load_game(c, &d) == 0 && d == kData && alone());                                                   // stopped while writing: the old one counts
    fs::remove_all(h.save()); put("~old", true, "old"); put("~new", true, "new"); CHECK(load_game(c, &d) == 0 && d == "new" && alone());   // stopped between the two renames: the new one is complete
    fs::remove_all(h.save()); put("~old", true, "old"); CHECK(load_game(c, &d) == 0 && d == "old" && alone());
    put("~old", true, "old"); CHECK(load_game(c, &d) == 0 && d == "old" && alone()); CHECK(save_game(c) == 0); put("~old", true, "old"); CHECK(load_game(c, &d) == 0 && d == kData && alone());   // stopped before the old one was removed
    HANDLE f = CreateFileW((h.save() / "SYS-DATA").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); CHECK(f != INVALID_HANDLE_VALUE); CHECK(save_game(c, "short") == 0xFFFFFFFF8002B402ull); CloseHandle(f); CHECK(load_game(c, &d) == 0 && d == kData && alone());   // another program holds the folder
    CHECK(save_game(c, "short") == 0 && load_game(c, &d) == 0 && d == "short");
}
static void t_savefixed(Ppu& c) {
    Home h; static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back), fx = native_descriptor(fixed_back); u32 list = mem(16); memset(g + list, 0, 16); auto fixed = [&](bool save, const char* prefix, u32 dirs, auto f) { again(); f(); st32(g + list + 8, str(prefix)); u32 b = set_buffer(dirs, 2, 112); return save ? L(cellSaveDataFixedSave2, 0, list, b, fx, st, fi, ~0u, 7) : L(cellSaveDataFixedLoad2, 0, list, b, fx, st, fi, ~0u, 7); };
    G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, "hello" } }; CHECK(fixed(true, "TEST-FIXED-", 1, [] {}) == 0 && G.dirs == "0:" && G.user == 7 && slurp(h.save() / "SYS-DATA") == "hello"); G.steps = { { 0, 0, "SYS-DATA", 0, 5, 5, "" } }; CHECK(fixed(false, "TEST-FIXED-", 1, [] { G.option = 1; G.param = false; }) == 0 && G.dirs == "1:TEST-FIXED-,1 " && !memcmp(g + buffer, "hello", 5));
    for (const char* x : { "first", "secnd", "third" }) { G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, x } }; CHECK(fixed(true, "TEST-FIXED-", 1, [] {}) == 0 && slurp(h.save() / "SYS-DATA") == x); }   // saving again at once is asked again and done again
    G.steps = {}; CHECK(with(c, true, [] { G.list = "22"; }, "OTHER") == 0 && with(c, true, [] {}, "TEST-2") == 0); auto old = fs::file_time_type::clock::now() - std::chrono::hours(5); fs::last_write_time(h.save("TEST-2"), old);
    CHECK(fixed(true, "TEST|OTHER", 2, [] { G.option = 1; }) == 0 && G.dirs.starts_with("3:") && std::count(G.dirs.begin(), G.dirs.end(), ' ') == 2 && G.dirs.find("TEST-2") == std::string::npos);   // newest first, room for two
    st32(g + list + 4, 1); CHECK(fixed(true, "TEST", 2, [] { G.option = 1; }) == 0 && G.dirs.starts_with("2:TEST-2,1 TEST-FIXED-")); CHECK(fixed(true, "TEST", 1, [] { G.pick = "../BAD"; }) == 0xFFFFFFFF8002B404ull); CHECK(fixed(true, "TEST", 1, [] { G.option = 5; }) == 0xFFFFFFFF8002B404ull);
    std::string sfo = slurp(h.save() / "PARAM.SFO"); u64 r = L(cellSaveDataDelete2, ~0u); CHECK(r == 1 && slurp(h.save() / "PARAM.SFO") == sfo && fs::exists(h.save("OTHER")) && fs::exists(h.save("TEST-2")));   // nobody is there to say yes: nothing is deleted
}
// A made-up player, who says one answer after the other and then cancels. Without answers nobody is there. Every question has to be one that loses something, with the cursor on no
static u32 asked; static std::string error_shown; template <class F> static u64 player_says(std::vector<Answer> answers, F f) {
    std::atomic<bool> over{ false }; asked = 0; error_shown.clear(); player_decides = !answers.empty();
    std::thread player([&] { u32 last = 0; for (size_t i = 0; !over; Sleep(1)) { Dialog d; const u32 x = dialog_in_front(d); if (answers.empty() || !x || x == last || d.buttons == Buttons::NONE) continue; last = x; if (d.buttons == Buttons::OK) { if (d.error) error_shown = d.text; dialog_answer(x, Answer::YES); continue; } asked++; CHECK(d.cursor_on_no && d.destroys && d.can_cancel && d.text.find("load") == std::string::npos); dialog_answer(x, i < answers.size() ? answers[i++] : Answer::CANCEL); } });
    const u64 r = f(); over = true; player.join(); player_decides = false; return r;
}
// The player picks one to delete. Only this game's own go, only the one that was said yes to, and nothing when nobody answers (run it with TMX_YES=1 too)
static struct { u32 mark; const char* named; std::vector<const char*> of; s32 result; u32 seen, first; } P;
static u64 list_back(Ppu& c, u8*) {
    const u32 r = (u32)c.r[3], in = (u32)c.r[4], out = (u32)c.r[5]; P.first = rd(out); P.seen = rd(in); const u32 of = mem(48 * 8); memset(g + of, 0, 48 * 8); for (size_t i = 0; i < P.of.size(); i++) strcpy(text(g, of + 48 * (u32)i), P.of[i]);
    st32(g + out, P.mark); st32(g + out + 4, P.named ? str(P.named) : 0); st32(g + out + 8, (u32)P.of.size()); st32(g + out + 12, P.of.empty() ? 0 : of); st32(g + r, (u32)P.result); return 0;
}
static struct { const char* name; u32 option; s32 result; u32 seen; } N; static u64 name_back(Ppu& c, u8*) { const u32 r = A(0), in = A(1), out = A(2); N.seen = rd(in + 4); st32(g + out, N.name ? str(N.name) : 0); st32(g + out + 8, N.option); st32(g + r, (u32)N.result); return 0; }
static u32 gone_calls, gone_user, gone_kb; static s32 gone_result; static std::string gone_name; static u64 gone_back(Ppu& c, u8*) { gone_calls++; gone_user = rd(A(0) + 16); gone_name = text(g, A(1) + 4); gone_kb = rd(A(1) + 36); CHECK(rd(A(1) + 40)); st32(g + A(0), (u32)gone_result); return 0; }
// The saved games in a folder of their own (TMX_SAVES, brought.cpp): saves and trophies go there and are read there, everything else stays in the user folder
static void t_savesplace(Ppu& c) {
    Home h; struct Back { ~Back() { paths.saves.clear(); } } back; const fs::path to = h.dir / "Saved Games/Made up"; paths.saves = to.generic_string(); const std::string n = game_file().title_id + "-A"; G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, "hello" } }; CHECK(with(c, true, [] {}, n.c_str()) == 0); CHECK(slurp(to / "savedata" / n / "SYS-DATA") == "hello" && fs::exists(to / "savedata" / n / "PARAM.SFO")); CHECK(!fs::exists(h.dir / "dev_hdd0"));
    std::wstring w; auto at = [&](const char* p) { CHECK(!host_path(p, true, w)); return fs::path(w).generic_string(); }; CHECK(at("/dev_hdd0/home/00000001/trophy/X/Y") == (to / "trophy/X/Y").generic_string()); CHECK(at("/dev_hdd0/home/00000001") == to.generic_string()); CHECK(at("/dev_hdd0//home/./00000001/../00000001/a") == (to / "a").generic_string());
    for (const char* p : { "/dev_hdd0/home/00000002/a", "/dev_hdd0/home/000000011/a", "/dev_hdd0/game/X/a" }) CHECK(at(p) == (h.dir.generic_string() + p)); CHECK(!at("/dev_hdd1/home/00000001/a").starts_with(to.generic_string()));      // where that drive lies was settled at its first use, perhaps by another test
}
static Test t_savesplace_("savesplace", t_savesplace);
// The older form without a user: the game's own word is the sixth value, not the seventh
static void t_savelistdelete(Ppu& c) {
    Home h; const std::string one = game_file().title_id + "-A"; const u32 li = native_descriptor(list_back), back = native_descriptor(gone_back), list = mem(16); memset(g + list, 0, 16); st32(g + list + 8, str("*")); G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, "hello" } }; CHECK(with(c, true, [] {}, one.c_str()) == 0);
    auto ask = [&](Answer a) { P = { 1, nullptr, { one.c_str() }, 0, 99, 0 }; gone_calls = 0; gone_result = 0; const u32 b = set_buffer(8, 2, 48 * 8); return player_says({ a }, [&] { return L(cellSaveDataListDelete, list, b, li, back, ~0u, 4242, 7); }); };
    CHECK(ask(Answer::NO) == 1 && P.seen == 1 && !gone_calls && fs::exists(h.save(one.c_str()))); CHECK(ask(Answer::YES) == 0 && gone_calls == 1 && gone_user == 4242 && gone_name == one && !fs::exists(h.save(one.c_str())));
}
static Test t_savelistdelete_("savelistdelete", t_savelistdelete);
static void t_savedelete(Ppu& c) {
    Home h; const std::string id = game_file().title_id, one = id + "-A", two = id + "-B"; static u32 li = native_descriptor(list_back), back = native_descriptor(gone_back); u32 list = mem(16); memset(g + list, 0, 16);
    auto make = [&](const std::string& n, int hours) { G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, "hello" } }; CHECK(with(c, true, [] {}, n.c_str()) == 0); fs::last_write_time(h.save(n.c_str()), fs::file_time_type::clock::now() - std::chrono::hours(hours)); }; make(one, 9); make(two, 6); make("OTHER-GAME", 3);
    spill(h.dir / "dev_hdd0/home/00000001/KEEP.TXT", "mine"); spill(h.dir / "dev_hdd0/game/" / id / "USRDIR/KEEP.TXT", "mine");      // beside the saved games: nothing may reach it
    auto there = [&] { return std::string(fs::exists(h.save(one.c_str())) ? "A" : "") + (fs::exists(h.save(two.c_str())) ? "B" : "") + (fs::exists(h.save("OTHER-GAME") / "SYS-DATA") ? "O" : "") + (slurp(h.dir / "dev_hdd0/home/00000001/KEEP.TXT") == "mine" && slurp(h.dir / "dev_hdd0/game/" / id / "USRDIR/KEEP.TXT") == "mine" ? "" : " MORE IS GONE"); };
    auto ask = [&](const char* prefix, std::vector<const char*> of, u32 seen, std::vector<Answer> answers, s32 result = 0, u32 mark = 1, const char* named = nullptr) {
        st32(g + list + 8, str(prefix)); P = { mark, named, of, result, 99, 0 }; gone_calls = 0; u32 b = set_buffer(8, 2, 48 * 8); const u64 r = player_says(answers, [&] { return L(cellSaveDataUserListDelete, 0, list, b, li, back, ~0u, 7); }); CHECK(P.seen == seen && P.first == 1); return r; };
    const std::vector<const char*> all = { one.c_str(), two.c_str(), "OTHER-GAME" }; const Answer YES = Answer::YES, NO = Answer::NO; const u64 BAD = 0xFFFFFFFF8002B404ull;
    CHECK(ask("*", all, 2, {}) == 1 && there() == "ABO" && !gone_calls);                                                                    // nobody is there: no yes is made up
    CHECK(ask("*", all, 2, { NO, NO }) == 1 && there() == "ABO" && !gone_calls); CHECK(ask("*", all, 2, { Answer::CANCEL }) == 1 && there() == "ABO");
    CHECK(ask("*", all, 2, {}, 1) == 0 && there() == "ABO"); CHECK(ask("*", all, 2, {}, -2) == 0xFFFFFFFF8002B401ull && there() == "ABO");      // the game leaves it at the list
    // names that would lead out of the folder, or to more than was asked for, find nothing, whatever the player says
    for (const char* p : { "", "..", ".", "../", "/", "**", "*|", "?", "|", "|*", "*.*", "..|../..", "\\" }) CHECK(ask(p, all, 0, { YES, YES, YES }) == 1 && there() == "ABO" && !gone_calls);
    CHECK(ask("*", { "", ".", "..", "../savedata", "*", "../../game", "C:", (one + "/..").c_str() }, 2, { YES, YES, YES }) == 1 && there() == "ABO"); CHECK(ask("*", { "OTHER-GAME" }, 2, { YES }) == 1 && there() == "ABO");      // nor what the list function names itself
    CHECK(ask("*", all, 2, { NO, NO }, 0, 0, "../..") == 1 && there() == "ABO"); CHECK(ask("*", all, 2, { YES }, 0, 0) == BAD && ask("*", all, 2, { YES }, 0, 9) == BAD && there() == "ABO"); CHECK(L(cellSaveDataUserListDelete, 0, list, 0, li, back, ~0u, 7) == BAD);
    {   // a state left over from saving, which another program holds: nothing is deleted, or the old one would come back
        const fs::path left = h.save((one + "~old").c_str()); spill(left / "SYS-DATA", "old"); fs::copy_file(h.save(one.c_str()) / "PARAM.SFO", left / "PARAM.SFO"); HANDLE f = CreateFileW((left / "SYS-DATA").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); CHECK(f != INVALID_HANDLE_VALUE);
        CHECK(ask(one.c_str(), all, 1, { YES }) == 0xFFFFFFFF8002B402ull && there() == "ABO" && !gone_calls && error_shown.find("could not be deleted") != std::string::npos); CloseHandle(f); }
    make(one, 9); auto old = [&](std::vector<Answer> a) { return player_says(a, [&] { return L(cellSaveDataDelete2, ~0u); }); }; auto hold = [&](const std::string& n) { HANDLE f = CreateFileW((h.save(n.c_str()) / "SYS-DATA").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); CHECK(f != INVALID_HANDLE_VALUE); return f; };
    {   // a file of the saved game itself, held open by another program: the player hears of it, and nothing at all is lost
        const std::string sfo = slurp(h.save(one.c_str()) / "PARAM.SFO"); auto whole = [&] { return there() == "ABO" && slurp(h.save(one.c_str()) / "PARAM.SFO") == sfo && slurp(h.save(one.c_str()) / "SYS-DATA") == "hello" && !fs::exists(h.save((one + "~gone").c_str())) && error_shown.find("could not be deleted") != std::string::npos; };
        HANDLE f = hold(one); CHECK(ask(one.c_str(), all, 1, { YES }) == 0xFFFFFFFF8002B402ull && !gone_calls && whole()); CHECK(old({ YES, NO, NO }) == 1 && asked == 3 && whole()); CloseHandle(f); }
    {   // what is left of a deletion that was stopped in the middle, held as well: no list shows it. It goes when the game saves under that name again
        fs::rename(h.save(one.c_str()), h.save((one + "~gone").c_str())); HANDLE f = hold(one + "~gone"); CHECK(ask("*", all, 1, { NO }) == 1 && asked == 1); CHECK(old({ NO, NO }) == 1 && asked == 2 && there() == "BO"); CloseHandle(f); make(one, 9); CHECK(there() == "ABO" && !fs::exists(h.save((one + "~gone").c_str()))); }
    // what the done function hears and says: every file in whole KB and 35 for the console's own, as when loading, without what the player put there
    spill(h.save(one.c_str()) / "MORE.BIN", std::string(2049, 'm')); spill(h.save(one.c_str()) / "about this one.txt", kData); CHECK(ask(one.c_str(), all, 1, { YES }) == 0 && there() == "BO" && gone_kb == 1 + 3 + 35);
    for (auto [says, back] : std::initializer_list<std::pair<s32, u64>>{ { 1, 0 }, { 2, 0 }, { -1, 0xFFFFFFFF8002B401ull }, { -5, 0xFFFFFFFF8002B401ull }, { 3, BAD }, { -6, BAD } }) { make(one, 9); gone_result = says; CHECK(ask(one.c_str(), all, 1, { YES }) == back && gone_calls == 1 && there() == "BO" && gone_kb == 36 && error_shown.empty() == !back); } gone_result = 0; make(one, 9);
    spill(h.save(one.c_str()) / "backup/x.txt", "mine"); CHECK(ask("*", all, 2, { YES }, 0, 0, one.c_str()) == 0 && gone_calls == 1 && !fs::exists(h.save(one.c_str()) / "PARAM.SFO") && slurp(h.save(one.c_str()) / "backup/x.txt") == "mine" && !fs::exists(h.save((one + "~old").c_str())));      // the player's own folder stays, and the saved game counts as deleted
    fs::remove_all(h.save(one.c_str())); make(one, 9);
    CHECK(ask("*", all, 2, { NO, YES }) == 0 && there() == "BO" && gone_calls == 1 && gone_name == one && gone_user == 7); make(one, 9);      // the newest is asked about first
    CHECK(ask("*", all, 2, { YES }, 0, 4) == 0 && there() == "BO" && gone_name == one); make(one, 9); CHECK(ask("*", all, 2, { YES }, 0, 2) == 0 && there() == "BO"); make(one, 9); CHECK(ask("*", all, 2, { YES }, 0, 3) == 0 && there() == "AO" && gone_name == two);      // the oldest, the last, the newest
    CHECK(ask("*", all, 1, { YES }) == 0 && there() == "O"); CHECK(ask("*", all, 0, { YES }) == 1 && there() == "O" && !gone_calls); CHECK(ask("OTHER", all, 1, { YES }) == 0 && there().empty() && gone_name == "OTHER-GAME");      // another game's only when the game asks for it by name
    // the game names the one that goes, and says whether the player is still asked
    make(one, 9); make(two, 6); make("OTHER-GAME", 3); static u32 nm = native_descriptor(name_back); auto fixed = [&](const char* name, u32 option, std::vector<Answer> answers, s32 result = 0, const char* prefix = "*") {
        st32(g + list + 8, str(prefix)); N = { name, option, result, 99 }; gone_calls = 0; const u32 b = set_buffer(8, 2, 48 * 8); return player_says(answers, [&] { return L(cellSaveDataFixedDelete, list, b, nm, back, ~0u, 7); }); };
    CHECK(fixed(two.c_str(), 0, {}) == 1 && N.seen == 2 && there() == "ABO" && !gone_calls); CHECK(fixed(two.c_str(), 0, { NO }) == 1 && asked == 1 && there() == "ABO"); CHECK(fixed(two.c_str(), 1, {}, 1) == 0 && there() == "ABO" && !gone_calls); CHECK(fixed(two.c_str(), 1, {}, -4) == 0xFFFFFFFF8002B401ull && there() == "ABO");
    CHECK(fixed(nullptr, 1, {}) == BAD && fixed(two.c_str(), 2, { YES }) == BAD && there() == "ABO"); for (const char* n : { "", ".", "..", "*", "../savedata", "OTHER-GAME", "C:" }) CHECK(fixed(n, 1, { YES }) == 1 && !gone_calls && there() == "ABO");
    CHECK(fixed(two.c_str(), 0, { YES }) == 0 && asked == 1 && there() == "AO" && gone_calls == 1 && gone_name == two && gone_user == 7 && gone_kb == 36); CHECK(fixed(one.c_str(), 1, {}) == 0 && asked == 0 && there() == "O" && gone_name == one); CHECK(fixed("OTHER-GAME", 1, {}, 0, "OTHER") == 0 && there().empty());
    // the older call with the console's own list
    make(one, 9); make(two, 6); CHECK(old({}) == 1 && there() == "AB"); CHECK(old({ NO, YES }) == 0 && there() == "A"); CHECK(old({ Answer::CANCEL }) == 1 && there() == "A");
}
// The player picks one to load: nobody is there, so the first one asked about is taken, and that is the one that the game wants marked
static void t_savelist(Ppu& c) {
    Home h; static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back), li = native_descriptor(list_back); u32 list = mem(16); memset(g + list, 0, 16); st32(g + list + 8, str("TEST")); int hours = 9;
    for (const char* n : { "TEST-A", "TEST-B", "TEST-C" }) { G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, std::string(n + 5) + "data" } }; CHECK(with(c, true, [] {}, n) == 0); fs::last_write_time(h.save(n), fs::file_time_type::clock::now() - std::chrono::hours(hours)); hours -= 3; }
    const std::vector<const char*> all = { "TEST-A", "TEST-B", "TEST-C" }; auto load = [&](u32 mark, const char* named, std::vector<const char*> of, s32 result = 0) { P = { mark, named, of, result, 0, 0 }; again(); G.param = false; G.steps = { { 0, 0, "SYS-DATA", 0, 5, 5, "" } }; memset(g + buffer, '-', 5); u32 b = set_buffer(4, 2, 256); const u64 r = L(cellSaveDataListLoad2, 0, list, b, li, st, fi, ~0u, 7); CHECK(P.seen == 3 && P.first == 1); return r; };
    auto got = [] { return std::string((const char*)g + buffer, 5); };
    CHECK(load(3, nullptr, all) == 0 && got() == "Cdata"); CHECK(load(4, nullptr, all) == 0 && got() == "Adata"); CHECK(load(0, "TEST-B", all) == 0 && got() == "Bdata" && G.user == 7);      // newest, oldest, by name
    CHECK(load(1, nullptr, all) == 0 && got() == "Cdata"); CHECK(load(2, nullptr, all) == 0 && got() == "Adata"); CHECK(load(1, nullptr, { "TEST-B" }) == 0 && got() == "Bdata");      // first and last (the newest stands first), and only what the game names
    st32(g + list + 4, 1); CHECK(load(1, nullptr, all) == 0 && got() == "Adata"); CHECK(load(3, nullptr, all) == 0 && got() == "Cdata"); st32(g + list + 4, 0);      // the oldest first: the newest is still found
    CHECK(load(1, nullptr, {}) == 1 && got() == "-----"); CHECK(load(1, nullptr, { "OTHER" }) == 1 && !G.files); CHECK(load(1, nullptr, all, 1) == 0 && got() == "-----"); CHECK(load(1, nullptr, all, -2) == 0xFFFFFFFF8002B401ull); CHECK(load(9, nullptr, all) == 0xFFFFFFFF8002B404ull); CHECK(load(0, nullptr, all) == 0xFFFFFFFF8002B404ull);
}
// The player saves and picks where. What is there is only written over after a yes to exactly that; the new one has another question. Without a player only the new one is taken
static struct { u32 where; const char* name; } F; static u64 list_new_back(Ppu& c, u8* m) { const u32 out = A(2); list_back(c, m); if (F.name) { const u32 f = mem(16); memset(g + f, 0, 16); st32(g + f, F.where); st32(g + f + 4, *F.name ? str(F.name) : 0); st32(g + out + 16, f); } return 0; }
static void t_savepick(Ppu& c) {
    Home h; static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back), li = native_descriptor(list_new_back); u32 list = mem(16); memset(g + list, 0, 16); st32(g + list + 8, str("TEST")); std::string said;
    auto fill = [&] { int hours = 9; for (const char* n : { "TEST-A", "TEST-B", "TEST-C" }) { G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, std::string(n + 5) + "data" } }; CHECK(with(c, true, [] {}, n) == 0); fs::last_write_time(h.save(n), fs::file_time_type::clock::now() - std::chrono::hours(hours)); hours -= 3; } fs::remove_all(h.save("TEST-N")); };
    auto save = [&](std::vector<Answer> answers, u32 mark, const char* named, std::vector<const char*> of, u32 where, const char* fresh) {      // said: the questions, by the last letter of the folder, N for the new one
        fill(); P = { mark, named, of, 0, 0, 0 }; F = { where, fresh }; again(); G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, "later" } }; said.clear(); const u32 b = set_buffer(4, 2, 256); std::atomic<bool> over{ false }; player_decides = !answers.empty();
        std::thread player([&] { u32 last = 0; for (size_t i = 0; !over; Sleep(1)) { Dialog d; const u32 x = dialog_in_front(d); if (answers.empty() || !x || x == last || d.buttons == Buttons::NONE) continue; last = x; if (d.buttons == Buttons::OK) { dialog_answer(x, Answer::YES); continue; }
            const bool old = d.text.find("write over") != std::string::npos; CHECK(d.can_cancel && d.cursor_on_no == old && d.destroys == old && old != (d.text.find("new saved game") != std::string::npos)); said += old ? d.text.back() : 'n'; dialog_answer(x, i < answers.size() ? answers[i++] : Answer::CANCEL); } });
        static u32 turn = 0; const u32 own = (u32)c.r[1] + 0x70; const u64 kept = ld64(g + own); u64 r; if (!(turn++ & 1)) { st64(g + own, 7); r = L(cellSaveDataUserListSave, 0, 0, list, b, li, st, fi, ~0u); st64(g + own, kept); } else r = L(cellSaveDataListSave2, 0, list, b, li, st, fi, ~0u, 7); over = true; player.join(); player_decides = false; return r; };
    auto holds = [&](const char* a, const char* b, const char* c_, const char* n) { auto s = [&](const char* x) { return fs::exists(h.save(x)) ? slurp(h.save(x) / "SYS-DATA") : std::string(); }; return s("TEST-A") == a && s("TEST-B") == b && s("TEST-C") == c_ && s("TEST-N") == n; };
    const std::vector<const char*> all = { "TEST-A", "TEST-B", "TEST-C" }; const Answer YES = Answer::YES, NO = Answer::NO;
    // nobody is there: the new one, wherever the mark is, and nothing if there is none
    CHECK(save({}, 5, nullptr, all, 0, "TEST-N") == 0 && holds("Adata", "Bdata", "Cdata", "later") && G.user == 7 && G.fresh == 1); CHECK(save({}, 0, "TEST-B", all, 1, "TEST-N") == 0 && holds("Adata", "Bdata", "Cdata", "later")); CHECK(save({}, 1, nullptr, all, 0, nullptr) == 1 && holds("Adata", "Bdata", "Cdata", "") && !G.files);
    // the player: the new one first or last, the newest stands first in the list
    CHECK(save({ YES }, 5, nullptr, all, 1, "TEST-N") == 0 && said == "n" && holds("Adata", "Bdata", "Cdata", "later")); CHECK(save({ NO, YES }, 1, nullptr, all, 0, "TEST-N") == 0 && said == "nC" && holds("Adata", "Bdata", "later", "") && G.fresh == 0); CHECK(save({ YES }, 1, nullptr, all, 1, "TEST-N") == 0 && said == "C" && holds("Adata", "Bdata", "later", ""));
    CHECK(save({ NO, NO, NO, YES }, 1, nullptr, all, 1, "TEST-N") == 0 && said == "CBAn" && holds("Adata", "Bdata", "Cdata", "later")); CHECK(save({ YES }, 0, "TEST-B", all, 0, "TEST-N") == 0 && said == "B" && holds("Adata", "later", "Cdata", "")); CHECK(save({ YES }, 4, nullptr, all, 0, "TEST-N") == 0 && said == "A" && holds("later", "Bdata", "Cdata", ""));
    CHECK(save({ YES }, 3, nullptr, all, 0, "TEST-N") == 0 && said == "C"); CHECK(save({ YES }, 2, nullptr, all, 1, "TEST-N") == 0 && said == "n"); CHECK(save({ YES }, 0, "TEST-N", all, 1, "TEST-N") == 0 && said == "n");
    // no to all, cancel, only what the game names, and a new one whose name is there already
    CHECK(save({ NO, NO, NO, NO }, 5, nullptr, all, 0, "TEST-N") == 1 && said == "nCBA" && holds("Adata", "Bdata", "Cdata", "") && !G.files); CHECK(save({ NO, Answer::CANCEL }, 5, nullptr, all, 0, "TEST-N") == 1 && said == "nC" && holds("Adata", "Bdata", "Cdata", ""));
    CHECK(save({ NO }, 5, nullptr, { "TEST-B" }, 0, "TEST-N") == 1 && said == "nB"); CHECK(save({ YES }, 5, nullptr, {}, 0, "TEST-B") == 0 && said == "B" && holds("Adata", "later", "Cdata", "")); CHECK(save({}, 5, nullptr, all, 0, "TEST-B") == 1 && holds("Adata", "Bdata", "Cdata", ""));
    // what makes no sense
    for (const char* wrong : { "", "..", "TEST/N" }) CHECK(save({}, 5, nullptr, all, 0, wrong) == 0xFFFFFFFF8002B404ull); CHECK(save({}, 5, nullptr, all, 2, "TEST-N") == 0xFFFFFFFF8002B404ull); CHECK(save({}, 6, nullptr, all, 0, "TEST-N") == 0xFFFFFFFF8002B404ull && holds("Adata", "Bdata", "Cdata", ""));
}
static void t_noyes(Ppu&) {   // a yes that loses something is never made up, wherever the cursor stands
    Dialog d; d.buttons = Buttons::YES_NO; d.text = "Go on?"; CHECK(dialog_ask(d) == Answer::YES); d.destroys = true; for (bool no : { false, true }) for (bool repeats : { false, true }) { d.cursor_on_no = no; d.repeats_ok = repeats; d.text += "?"; CHECK(dialog_ask(d) == Answer::NO); }
    CHECK(player_says({ Answer::YES }, [&] { d.can_cancel = d.cursor_on_no = true; return (u64)dialog_ask(d); }) == (u64)Answer::YES);
}
static void t_savebusy(Ppu& c) {
    Home h; G.steps = {}; again(); G.wait = 300; static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back); u32 b = set_buffer(0, 2, 112), dir = str("TEST-FIXED-"); std::atomic<int> fine{ 0 }, busy{ 0 }; (void)c;
    go(c, 2, [&](Ppu& x, int i) { Sleep(i * 100); u64 r = run(x, find_library("cellSaveDataAutoSave2"), { 0, dir, 0, b, st, fi, ~0u, 0 }); fine += r == 0; busy += r == 0xFFFFFFFF8002B408ull; }); CHECK(fine == 1 && busy == 1); CHECK(save_game(c) == 0);
}

static void t_saveclose(Ppu& c) {                                     // the window is closed while a save is being written: the program stays until it is done, longer than it waits for the game
    Home h; G.steps = {}; again(); G.wait = 7000; static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back); u32 b = set_buffer(0, 2, 112), dir = str("TEST-FIXED-"); std::atomic<int> fine{ 0 }; (void)c; player_start(true); u64 closed = 0, t = micros();
    go(c, 2, [&](Ppu& x, int i) { if (!i) { fine += run(x, find_library("cellSaveDataAutoSave2"), { 0, dir, 0, b, st, fi, ~0u, 0 }) == 0; return; } while (!saves_running()) Sleep(1); while (!gpu::window_hooks.may_close()) Sleep(10); closed = micros() - t; CHECK(!saves_running()); }); CHECK(fine == 1 && closed > 6900000 && closed < 9000000); dialogs_give_up = player_decides = false; gpu::window_hooks = {};
}

static void t_saveend(Ppu& c) {                                       // the game ends itself while another thread of it writes: that one gets done first. The writing thread itself waits for nobody, and without a save there is nothing to wait for
    Home h; G.steps = {}; again(); G.wait = 1500; static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back); u32 b = set_buffer(0, 2, 112), dir = str("TEST-FIXED-"); std::atomic<int> fine{ 0 }; (void)c; u64 waited = 0, t = micros(); saves_finish(); CHECK(micros() - t < 50000);
    go(c, 2, [&](Ppu& x, int i) { if (!i) { fine += run(x, find_library("cellSaveDataAutoSave2"), { 0, dir, 0, b, st, fi, ~0u, 0 }) == 0; return; } while (!saves_running()) Sleep(1); const u64 from = micros(); saves_finish(); waited = micros() - from; CHECK(!saves_running()); }); CHECK(fine == 1 && waited > 1300000 && waited < 4000000);
    static u64 own; own = ~0ull; static u32 from_inside = native_descriptor([](Ppu& c, u8* m) -> u64 { const u64 a = micros(); saves_finish(); own = micros() - a; return stat_back(c, m); }); again(); G.wait = 0; CHECK(run(c, find_library("cellSaveDataAutoSave2"), { 0, dir, 0, b, from_inside, fi, ~0u, 0 }) == 0 && own < 500000);
}

// ---- other programs, read-only files and what the player puts into the folder of a saved game
struct Hold {   // keeps a file from being opened or moved, for good or for some milliseconds
    std::atomic<HANDLE> f; HANDLE t = nullptr; u32 ms; void off() { HANDLE h = f.exchange(INVALID_HANDLE_VALUE); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    Hold(const fs::path& p, u32 ms_ = 0, DWORD share = 0) : f(CreateFileW(p.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr)), ms(ms_) { CHECK(f != INVALID_HANDLE_VALUE); if (ms) t = CreateThread(nullptr, 0, [](void* x) -> DWORD { Sleep(((Hold*)x)->ms); ((Hold*)x)->off(); return 0; }, this, 0, nullptr); }
    ~Hold() { if (t) { WaitForSingleObject(t, INFINITE); CloseHandle(t); } off(); }
};
// One that another program holds is not in a list. The game goes on without it, and what it saves there does not replace the state it never saw
static void t_saveunseen(Ppu& c) {
    Home h; static u32 st = native_descriptor(stat_back), fi = native_descriptor(file_back), li = native_descriptor(list_back); const u32 list = mem(16); memset(g + list, 0, 16); st32(g + list + 8, str("TEST"));
    for (const char* n : { "TEST-A", "TEST-C" }) { G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, std::string(n + 5) + "data" } }; CHECK(with(c, true, [] {}, n) == 0); }
    { Hold k(h.save("TEST-C") / "PARAM.SFO"); P = { 1, nullptr, { "TEST-C" }, 0, 0, 0 }; again(); G.param = false; G.steps = {}; CHECK(L(cellSaveDataListLoad2, 0, list, set_buffer(4, 2, 256), li, st, fi, ~0u, 7) == 1); CHECK(P.seen == 1 && !G.files); }
    G.steps = { { 1, 0, "SYS-DATA", 0, 5, 5, "later" } }; CHECK(with(c, true, [] {}, "TEST-C") == 0); CHECK(slurp(h.save("TEST-C") / "SYS-DATA") == "later" && slurp(h.save("TEST-C~kept1") / "SYS-DATA") == "Cdata");
}
static void t_saveheld(Ppu& c) {
    Home h; std::string d; fs::path o = h.save("TEST-FIXED-~old"), n = h.save("TEST-FIXED-~new"), kept = h.save("TEST-FIXED-~kept1"); CHECK(save_game(c) == 0); { Hold k(h.save() / "SYS-DATA", 150); CHECK(load_game(c, &d) == 0 && d == kData); } { Hold k(h.save() / "PARAM.SFO", 150); CHECK(load_game(c, &d) == 0 && d == kData); }   // for a moment: nobody notices
    { Hold k(h.save() / "SYS-DATA"); CHECK(load_game(c) == 0xFFFFFFFF8002B402ull && G.stats == 0); CHECK(save_game(c, "fresh") == 0xFFFFFFFF8002B402ull); }                   // for long: not "damaged" and not "no save"
    CHECK(save_game(c, "fresh") == 0 && slurp(kept / "SYS-DATA") == kData && load_game(c, &d) == 0 && d == "fresh"); CHECK(save_game(c, "later") == 0 && slurp(kept / "SYS-DATA") == kData && !fs::exists(h.save("TEST-FIXED-~kept2")) && !fs::exists(o));   // the game went on without it: the state it never saw is kept, once
    { Hold k(h.save() / "PARAM.SFO"); CHECK(load_game(c) == 0xFFFFFFFF8002B402ull && G.stats == 0); } CHECK(load_game(c, &d) == 0 && d == "later"); CHECK(save_game(c, "later") == 0);
    // stopped between the two renames, and at the next start the new state cannot be moved: nothing may be removed
    fs::remove_all(kept); fs::remove_all(h.save("TEST-FIXED-~kept2")); fs::copy(h.save(), n); spill(n / "SYS-DATA", "newer"); fs::rename(h.save(), o); { Hold k(n / "SYS-DATA", 0, FILE_SHARE_READ); CHECK(load_game(c) == 0xFFFFFFFF8002B402ull && save_game(c, "empty") == 0xFFFFFFFF8002B402ull); CHECK(slurp(o / "SYS-DATA") == "later" && slurp(n / "SYS-DATA") == "newer"); } CHECK(load_game(c, &d) == 0 && d == "newer" && !fs::exists(o) && !fs::exists(n));
}
static void t_saveforeign(Ppu& c) {
    Home h; std::string d; auto once = [&](const std::string& x) { return save_game(c, x) == 0 && load_game(c, &d) == 0 && d == x && !fs::exists(h.save("TEST-FIXED-~old")) && !fs::exists(h.save("TEST-FIXED-~new")); }; CHECK(once("zero"));
    SetFileAttributesW((h.save() / "SYS-DATA").c_str(), FILE_ATTRIBUTE_READONLY); SetFileAttributesW((h.save() / "PARAM.SFO").c_str(), FILE_ATTRIBUTE_READONLY); for (const char* x : { "one", "two", "three" }) CHECK(once(x));   // copied back from a backup
    spill(h.save() / "my backup/deep/x.txt", "mine"); spill(h.save() / "read me first.txt", "note"); for (const char* x : { "four", "five" }) CHECK(once(x)); CHECK(slurp(h.save() / "my backup/deep/x.txt") == "mine" && slurp(h.save() / "read me first.txt") == "note" && G.count == 2);   // the player's own things stay and do not count
}

// ---- users
static u32 user_result, user_number, user_own; static std::string user_name; static int user_calls;
static u64 on_user(Ppu& c, u8* m) { user_result = A(0); user_number = rd(A(1)); user_name = string_at(A(1) + 4, 64); user_own = A(2); user_calls++; (void)m; return 0; }
static void t_users(Ppu& c) {
    u32 n = mem(4), l = mem(64), now = mem(4); memset(g + l, 0xFF, 64); CHECK(L(cellUserInfoGetList, n, l, now) == 0 && rd(n) == 1 && rd(l) == 1 && rd(now) == 1); for (u32 i = 1; i < 16; i++) CHECK(rd(l + 4 * i) == 0); CHECK(L(cellUserInfoGetList, 0, l, now) == 0xFFFFFFFF8002C303ull && L(cellUserInfoGetList, 0, 0, now) == 0);
    u32 s = mem(20), f = native_descriptor(on_user); memset(g + s, 0, 20); st32(g + s, str("Who plays?")); st32(g + s + 8, 1); st32(g + s + 12, l); user_calls = 0; CHECK(L(cellUserInfoSelectUser_SetList, s, f, ~0u, 77) == 0 && user_calls == 0); CHECK(L(cellUserInfoSelectUser_SetList, s, f, ~0u, 77) == 0xFFFFFFFF8002C301ull);
    CHECK(pump_until(c, [] { return user_calls; }) && user_result == 0 && user_number == 1 && user_name == "Player" && user_own == 77); st32(g + s + 8, 0); CHECK(L(cellUserInfoSelectUser_SetList, s, f, ~0u, 78) == 0); pump(c); CHECK(user_calls == 2 && user_result == 0x8002C304 && user_own == 78);
}

// ---- trophies, with the game's own files
static std::string steps; static u32 stop_at, abort_at; static u64 on_trophy(Ppu& c, u8* m) { (void)m; u32 s = A(1); steps += std::to_string(s) + ":" + std::to_string(A(2)) + "/" + std::to_string(A(3)) + " "; if (A(4) != 99) steps += "bad "; if (s == abort_at) { u32 h = A(0) + 1; L(sceNpTrophyAbortHandle, h); } return s == stop_at ? ~0ull : 0; }
#define T(x) (0xFFFFFFFF80022900ull | (x))
static void t_trophies(Ppu& c) {
    Home h; paths.disc = "game/disc"; paths.update = "game/update"; u32 id = mem(4), hd = mem(4), id_at = mem(12), sign = mem(160), space = mem(8), info = mem(1168), data = mem(16), top = mem(4), back = native_descriptor(on_trophy); memset(g + id_at, 0, 12); strcpy(text(g, id_at), "NPWR00295"); memset(g + sign, 0, 160); st32(g + sign, 0xB9DDE13B); stop_at = abort_at = 0; steps.clear();
    L(sceNpTrophyTerm); CHECK(L(sceNpTrophyCreateContext, id, id_at, sign, 0) == T(2) && L(sceNpTrophyTerm) == T(2)); CHECK(L(sceNpTrophyInit, 0, 0, ~0u, 0) == 0 && L(sceNpTrophyInit, 0, 0, ~0u, 0) == T(1));
    auto open = [&] { CHECK(L(sceNpTrophyCreateContext, id, id_at, sign, 0) == 0); CHECK(L(sceNpTrophyCreateHandle, hd) == 0); }; open(); auto left = [&] { st64(g + space, 5); CHECK(L(sceNpTrophyGetRequiredDiskSpace, rd(id), rd(hd), space, 0) == 0); return ld64(g + space); }; CHECK(left() == 4793728);   // the update's set, not the disc's
    CHECK(L(sceNpTrophyGetTrophyInfo, rd(id), rd(hd), 1, info, data) == T(4) && L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), 1, top) == T(4)); CHECK(L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0) == 0);
    CHECK(steps.starts_with("1:0/0 5:0/3 5:1/3 5:2/3 5:3/3 6:0/40 ") && steps.ends_with("6:40/40 7:0/4 7:1/4 7:2/4 7:3/4 7:4/4 8:0/0 ") && steps.find("bad") == std::string::npos && left() == 0);
    auto has = [&](u32 n) { CHECK(L(sceNpTrophyGetTrophyInfo, rd(id), rd(hd), n, info, data) == 0); return rd(data + 12) == 0x01000000;   /* the game reads one byte, 1AEE38 */ }; std::string grades; for (u32 i = 0; i < 40; i++) { if (i == 24) { st32(g + data + 12, 7); CHECK(L(sceNpTrophyGetTrophyInfo, rd(id), rd(hd), i, info, data) == T(0x13) && rd(data + 12) == 7); continue; } CHECK(!has(i) && rd(data + 8) == i && rd(info) == i && !ld64(g + data)); grades += (char)('0' + rd(info + 4)); }   // 24 is a secret until the player has it
    CHECK(grades == "122222333334444444444444444444444444444");
    memset(g + info, 0xEE, 1168); has(1); CHECK(string_at(info + 8, 128) == "TMA" && string_at(info + 136) == "Complete Story mode without dying or switching cars in the garage." && rd(info + 1160) == 0 && rd(info + 1164) == 0xEEEEEEEE); CHECK(L(sceNpTrophyGetTrophyInfo, rd(id), rd(hd), 5, 0, data) == 0 && L(sceNpTrophyGetTrophyInfo, rd(id), rd(hd), 5, 0, 0) == T(6));
    CHECK(L(sceNpTrophyGetTrophyInfo, rd(id), rd(hd), 40, info, data) == T(0x20) && L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), 40, top) == T(0x20) && L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), 0, top) == T(0x14));
    CHECK(L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), 7, top) == 0 && rd(top) == ~0u && has(7) && ld64(g + data) > 63900000000000000ull && !has(8)); CHECK(L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), 7, top) == T(0x15));
    { u32 game_ = mem(1200), have = mem(32); memset(g + game_, 0xEE, 1200); memset(g + have, 0xEE, 32); CHECK(L(sceNpTrophyGetGameInfo, rd(id), rd(hd), game_, have) == 0 && rd(game_) == 40 && rd(game_ + 4) == 1 && rd(game_ + 8) + rd(game_ + 12) + rd(game_ + 16) == 39 && g[game_ + 20] && rd(game_ + 1176) == 0xEEEEEEEE); CHECK(rd(have) == 1 && rd(have + 4) == 0 && rd(have + 20) == 0xEEEEEEEE); CHECK(L(sceNpTrophyGetGameInfo, rd(id), rd(hd), 0, 0) == T(6)); }
    // the next start of the game
    CHECK(L(sceNpTrophyTerm) == 0 && L(sceNpTrophyInit, 0, 0, ~0u, 0) == 0); CHECK(L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), 8, top) == T(0x0A)); open(); steps.clear(); CHECK(L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0) == 0 && steps == "3:0/0 8:0/0 "); CHECK(has(7) && !has(8));
    for (u32 i = 1; i < 40; i++) if (i != 7) { CHECK(!has(0)); st32(g + top, 5); CHECK(L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), i, top) == 0 && rd(top) == (i == 39 ? 0 : ~0u)); } CHECK(has(0) && has(24) && rd(info + 1160) == 0x01000000);
    fs::path file = h.dir / "dev_hdd0/home/00000001/trophy/NPWR00295_00/TROPHIES.TXT"; CHECK(fs::exists(file)); { Hold k(file, 150); CHECK(L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0) == 0 && has(39)); } { Hold k(file); std::string was = steps; CHECK(L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0) == T(0x28) && left() == 0 && steps == was); } CHECK(std::count(steps.begin(), steps.end(), ' ') && L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0) == 0 && has(39) && has(1));   // held by another program: never an empty list in its place
    spill(file, "x\n\n3 17\n99 5\n4"); CHECK(L(sceNpTrophyDestroyHandle, rd(hd)) == 0 && L(sceNpTrophyDestroyContext, rd(id)) == 0 && L(sceNpTrophyDestroyContext, rd(id)) == T(0x0A) && L(sceNpTrophyDestroyHandle, rd(hd)) == T(0x11)); open(); CHECK(L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0) == 0 && has(3) && !has(4) && !has(7));   // odd lines are passed over
    CHECK(L(sceNpTrophyAbortHandle, rd(hd)) == 0 && L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), 8, top) == T(0x10) && L(sceNpTrophyGetRequiredDiskSpace, rd(id), rd(hd), space, 0) == T(0x10) && L(sceNpTrophyAbortHandle, 1000) == T(0x11));
    fs::remove(file); open(); stop_at = 6; CHECK(L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0) == T(0x0F) && !fs::exists(file)); stop_at = 0; abort_at = 5; CHECK(L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0) == T(0x10) && L(sceNpTrophyGetTrophyInfo, rd(id), rd(hd), 1, info, data) == T(0x10)); abort_at = 0;
    strcpy(text(g, id_at), "NPWR99999"); CHECK(L(sceNpTrophyCreateContext, id, id_at, sign, 0) == T(0x1B)); strcpy(text(g, id_at), "../../..."); CHECK(L(sceNpTrophyCreateContext, id, id_at, sign, 0) == T(0x18)); CHECK(L(sceNpTrophyTerm) == 0);
}

// ---- messages, text input, game data, browser, gamma
static u32 button, own, answers; static u64 on_button(Ppu& c, u8*) { button = A(0); own = A(1); answers++; return 0; }
static void t_messages(Ppu& c) {
    listen(c); u32 f = native_descriptor(on_button), t = str("Delete it?"); auto open = [&](u32 type, u32 at, u32 back) { answers = button = 0; return L(cellMsgDialogOpen2, type, at, back, 55, 0); }; auto answer = [&] { return pump_until(c, [] { return answers != 0; }) ? button : 0; };
    u64 t0 = micros();                                                 // before the question: held up behind it, the time to the answer would look too short
    CHECK(open(0x91, str("Yes one"), f) == 0 && answers == 0 && L(cellMsgDialogOpen2, 0x91, t, f, 0, 0) == 0xFFFFFFFF8002B101ull);
    CHECK(answer() == 1);
    CHECK(own == 55);
    CHECK(micros() - t0 > 300000);                                     // not at once: a player has to see it
    pump(c); CHECK(saw(0x121) && saw(0x122)); CHECK(open(0x191, t, f) == 0 && answer() == 2); CHECK(open(0xA0, t, f) == 0 && answer() == 1);
    CHECK(open(0x90, str("Try again?"), f) == 0 && answer() == 1 && open(0x90, str("Try again?"), f) == 0 && answer() == 2 && open(0x90, str("Try again?"), f) == 0 && answer() == 1);   // the same question straight away again: once no, so that nothing goes round for ever
    events.clear(); CHECK(open(0x91, t, f) == 0 && L(cellMsgDialogAbort) == 0); CHECK(!pump_until(c, [] { return answers != 0; }, 700) && saw(0x121) && saw(0x122)); events.clear(); CHECK(L(cellMsgDialogAbort) == 0); pump(c); CHECK(events.empty());
    CHECK(open(0x2081, t, f) == 0 && !pump_until(c, [] { return answers != 0; }, 700) && open(0x91, t, f) == 0xFFFFFFFF8002B101ull && L(cellMsgDialogAbort) == 0); CHECK(open(0xA1, t, 0) == 0); CHECK(pump_until(c, [&] { return L(cellMsgDialogOpen2, 0xA1, t, 0, 0, 0) == 0; }) && L(cellMsgDialogAbort) == 0);   // without a callback it goes away too
    for (u32 type : { 0x30u, 0x120u, 0x101u, 0x1010u, 0x3000u, 0x210u, 0x8u, 0x10000u }) CHECK(open(type, t, f) == 0xFFFFFFFF8002B301ull); CHECK(open(0x91, 0, f) == 0xFFFFFFFF8002B301ull && open(0x91, str(std::string(512, 'a').c_str()), f) == 0xFFFFFFFF8002B301ull); L(cellSysutilUnregisterCallback, 0);
    bool here = false; at_check_callback([&](Ppu&) { here = true; }); CHECK(!here); pump(c); CHECK(here); pump(c);
}
static u32 wide(const char16_t* s) { u32 a = mem(1100), i = 0; do st16(g + a + 2 * i, s[i]); while (s[i++]); return a; }
static u32 filter_calls, filter_length; static u64 on_filter(Ppu& c, u8*) { filter_calls++; filter_length = A(1); u32 to = A(0), n = 0; for (u32 k = 0; k < filter_length; k++) if (u32 x = (u32)ld16(g + A(0) + 2 * k); x < 128) st16(g + to + 2 * n++, x); st16(g + to + 2 * n, 0); return 1; }
static void t_typing(Ppu& c) {
    listen(c); u32 par = mem(20), in = mem(12), out = mem(12), res = mem(64); memset(g + par, 0, 20); st32(g + in, wide(u"Name?")); st32(g + in + 4, wide(u"J\u00FCrgen")); st32(g + in + 8, 16); auto want = [&](u32 room) { memset(g + res, 0xEE, 64); st32(g + out, 9); st32(g + out + 4, room); st32(g + out + 8, res); };
    CHECK(L(cellOskDialogAddSupportLanguage, 0x21000) == 0 && L(cellOskDialogSetKeyLayoutOption, 3) == 0 && L(cellOskDialogSetKeyLayoutOption, 0) == 0xFFFFFFFF8002B504ull && L(cellOskDialogSetInitialKeyLayout, 0) == 0 && L(cellOskDialogSetInitialKeyLayout, 2) == 0 && L(cellOskDialogSetInitialKeyLayout, 3) == 0xFFFFFFFF8002B504ull); want(20); CHECK(L(cellOskDialogUnloadAsync, out) == 0xFFFFFFFF8002B302ull && L(cellOskDialogAbort) == 0xFFFFFFFF8002B302ull);
    CHECK(L(cellOskDialogLoadAsync, ~0u, par, in) == 0 && L(cellOskDialogLoadAsync, ~0u, par, in) == 0xFFFFFFFF8002B101ull); CHECK(pump_until(c, [] { return saw(0x503); }) && saw(0x502) && !saw(0x504)); CHECK(L(cellOskDialogUnloadAsync, out) == 0 && rd(out) == 0 && text16_at(res, 30) == u"J\u00FCrgen"); pump(c); CHECK(saw(0x504));
    CHECK(L(cellOskDialogLoadAsync, ~0u, par, in) == 0); events.clear(); CHECK(pump_until(c, [] { return saw(0x503); })); want(3); CHECK(L(cellOskDialogUnloadAsync, out) == 0 && text16_at(res, 30) == u"J\u00FCr" && ld16(g + res + 8) == 0xEEEE);
    pump(c); events.clear(); CHECK(L(cellOskDialogLoadAsync, ~0u, par, in) == 0 && L(cellOskDialogAbort) == 0); pump(c); CHECK(saw(0x503)); want(20); CHECK(L(cellOskDialogUnloadAsync, out) == 0 && rd(out) == 2 && ld16(g + res) == 0xEEEE); CHECK(!pump_until(c, [] { return !saw(0x503); }, 700));
    // the game's look at the text: at the confirming, before FINISHED, and only for this one input
    CHECK(L(cellOskDialogDisableDimmer) == 0 && L(cellOskDialogExtRegisterConfirmWordFilterCallback, 0) == 0xFFFFFFFF8002B504ull && L(cellOskDialogExtRegisterConfirmWordFilterCallback, native_descriptor(on_filter)) == 0); pump(c); events.clear(); CHECK(L(cellOskDialogLoadAsync, ~0u, par, in) == 0 && filter_calls == 0);
    CHECK(pump_until(c, [] { return saw(0x503); }) && filter_calls == 1 && filter_length == 6); want(20); CHECK(L(cellOskDialogUnloadAsync, out) == 0 && rd(out) == 0 && text16_at(res, 30) == u"Jrgen"); pump(c); events.clear();
    CHECK(L(cellOskDialogLoadAsync, ~0u, par, in) == 0 && pump_until(c, [] { return saw(0x503); }) && filter_calls == 1); want(20); CHECK(L(cellOskDialogUnloadAsync, out) == 0 && text16_at(res, 30) == u"J\u00FCrgen"); pump(c);
    st32(g + in + 8, 513); CHECK(L(cellOskDialogLoadAsync, ~0u, par, in) == 0xFFFFFFFF8002B504ull); L(cellSysutilUnregisterCallback, 0);
}
static void t_gameerrors(Ppu& c) {
    Home h; listen(c); u64 t0 = micros(); CHECK(L(cellGameContentErrorDialog, 1, 0, 0) == 0 && micros() - t0 > 300000); pump(c); CHECK(events.empty()); CHECK(L(cellGameContentErrorDialog, 102, 500, str(game_file().title_id.c_str())) == 0); pump(c); CHECK(saw(0x101)); for (u32 k : { 3u, 99u, 103u, 200u, 202u }) CHECK(L(cellGameContentErrorDialog, k, 0, 0) == 0xFFFFFFFF8002CB07ull);
    fs::path p = h.dir / "dev_hdd0/game"; spill(p / "TESTDATA/USRDIR/a/b.bin", "x"); spill(p / "TESTDATA/PARAM.SFO", "x"); spill(p / "KEEP/a.bin", "x"); spill(p / game_file().title_id / "USRDIR/x", "x"); auto del = [&](const char* n) { return L(cellGameDeleteGameData, str(n)); };
    CHECK(del("TESTDATA") == 0 && !fs::exists(p / "TESTDATA") && fs::exists(p / "KEEP/a.bin") && del("TESTDATA") == 0xFFFFFFFF8002CB04ull); CHECK(del(game_file().title_id.c_str()) == 0xFFFFFFFF8002CB21ull && fs::exists(p / game_file().title_id / "USRDIR/x")); for (const char* n : { "", "..", "../home", "KEEP/a", "KEEP.", "." }) CHECK(del(n) == 0xFFFFFFFF8002CB07ull); CHECK(fs::exists(p / "KEEP/a.bin")); L(cellSysutilUnregisterCallback, 0);
}
static void t_gamma(Ppu& c) {
    auto set = [&](u32 out, double x) { c.f[1] = x; return L(cellVideoOutSetGamma, out); }; CHECK(set(0, 1.1) == 0 && display_gamma == 1.1f && set(0, 1.3) == 0xFFFFFFFF8002B223ull && set(0, 0.7) == 0xFFFFFFFF8002B223ull && set(1, 1.0) == 0xFFFFFFFF8002B225ull && display_gamma == 1.1f && set(0, 0.8f) == 0 && set(0, 1.0) == 0);
    u32 f = native_descriptor(on_button), k = mem(40); answers = 0; CHECK(L(cellWebBrowserInitialize, f, ~0u) == 0 && !answers); pump(c); CHECK(answers == 1 && button == 1); CHECK(L(cellWebBrowserShutdown) == 0); pump(c); CHECK(answers == 2 && button == 4); memset(g + k, 0xEE, 40);
    CHECK(L(cellWebBrowserConfigWithVer, k, 0x100) == 0 && L(cellWebBrowserConfigSetHeapSize, k, 5) == 0 && L(cellWebBrowserConfigSetFunction, k, 6) == 0 && L(cellWebBrowserConfigSetDisableTabs, k) == 0 && rd(k) == 0x100 && rd(k + 4) == 5 && rd(k + 16) == 6 && rd(k + 20) == 1 && rd(k + 36) == 0xEEEEEEEE && L(cellWebBrowserDestroy2) == 0);
    CHECK(!L(cellWebBrowserInitialize, f, ~0u)); pump(c); memset(g + k, 0xEE, 40); CHECK(!L(cellWebBrowserConfig2, k, 0x20000) && rd(k) == 0x20000); for (u64 r : { L(cellWebBrowserConfigSetFunction2, k, 0x20), L(cellWebBrowserConfigSetTabCount2, k, 1), L(cellWebBrowserConfigSetHeapSize2, k, 1 << 24), L(cellWebBrowserConfigSetFullScreen2, k, 1), L(cellWebBrowserConfigSetUnknownMIMETypeHook2, k, f, 0) }) CHECK(!r);
    CHECK(!L(cellWebBrowserEstimate2, k, k + 4) && rd(k + 4) == 1 << 20); answers = 0; CHECK(!L(cellWebBrowserCreate2, k, str("http://nowhere.invalid/")) && !answers); pump(c); CHECK(answers == 1 && button == 9); CHECK(!L(cellWebBrowserShutdown)); pump(c); CHECK(answers == 2 && button == 4);
}
static void list_item(Ppu& c) {      // what a list shows of one saved game
    CHECK(!save_game(c)); u32 d = mem(64), f = mem(1600), n = mem(16), name = str("TEST-FIXED-"); memset(g + d, 0xEE, 64); memset(g + f, 0xEE, 1600); memset(g + n, 0xEE, 16); CHECK(!L(cellSaveDataGetListItem, name, d, f, n, n + 4));
    CHECK(ld64(g + d + 8) > 1600000000 && ld64(g + d + 16) > 1600000000); CHECK(string_at(d + 24, 32) == "TEST-FIXED-" && g[d + 56] == 0xEE); CHECK(string_at(f, 128) == "Twisted" && string_at(f + 128, 128) == "Story" && string_at(f + 256, 1024) == "Level 1" && string_at(f + 1288, 8) == "1" && !rd(f + 1280) && g[f + 1552] == 0xEE); CHECK(!rd(n) && rd(n + 4) == 35 + 32 + 3);
    CHECK(!L(cellSaveDataGetListItem, name, 0, 0, 0, 0)); CHECK(L(cellSaveDataGetListItem, str("NOBODY-HAS-THIS"), d, f, n, n + 4) == 0xFFFFFFFF8002B40Bull); CHECK(L(cellSaveDataGetListItem, 0, d, f, n, n + 4) == 0xFFFFFFFF8002B404ull); CHECK(L(cellSaveDataGetListItem, str("no name"), d, f, n, n + 4) == 0xFFFFFFFF8002B404ull);
}
static Test t_item("listitem", list_item);
static Test tests[] = { { "savegame", t_savegame }, { "savecases", t_savecases }, { "saveparts", t_saveparts }, { "savecrash", t_savecrash }, { "savefixed", t_savefixed }, { "savelist", t_savelist }, { "savepick", t_savepick }, { "savedelete", t_savedelete }, { "noyes", t_noyes }, { "savebusy", t_savebusy }, { "saveclose", t_saveclose }, { "saveend", t_saveend }, { "saveheld", t_saveheld }, { "saveunseen", t_saveunseen }, { "saveforeign", t_saveforeign }, { "users", t_users }, { "trophies", t_trophies }, { "messages", t_messages }, { "typing", t_typing }, { "gameerrors", t_gameerrors }, { "gamma", t_gamma } };
