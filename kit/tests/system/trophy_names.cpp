// The names of the game's trophies for RecompLauncher: from a trophy file made here (TROPHY.TRP), through the game's own calls, to the line that a pretended launcher reads. Needs no game.
#include "test.h"
#include "launcher_channel.h"
#include "menu_texts.h"
#include "trophies.h"
#include <filesystem>
#include <fstream>
namespace fs = std::filesystem; static u64 on_names(Ppu&, u8*) { return 0; }
static std::string packed(const std::vector<std::pair<std::string, std::string>>& files) {      // 64 bytes, then 64 for each file: name, place, size
    auto big = [](u64 v, int n) { std::string s; for (int i = n; i--;) s += (char)(v >> 8 * i); return s; }; size_t at = 64 + 64 * files.size(); std::string head = big(0xDCA24D00, 4) + big(1, 4) + big(0, 8) + big(files.size(), 4) + big(64, 4), body; head.resize(64);
    for (auto& [n, d] : files) { std::string e = n; e.resize(32); e += big(at + body.size(), 8) + big(d.size(), 8); e.resize(64); head += e; body += d; } return head + body;
}
static void trophy_names(Ppu& c) {
    const std::string user = paths.user, disc = paths.disc, update = paths.update; const char* o = getenv("TMX_TEST_OUT"); const fs::path dir = fs::path(o ? o : "build/tests/system") / ("names_" + std::to_string(GetCurrentProcessId())); std::error_code e; fs::remove_all(dir, e);
    auto game = [&](const char* id, const std::string& conf, const std::string& words, const std::string& french) { const fs::path p = dir / "disc/PS3_GAME/TROPDIR" / (std::string(id) + "_00"); fs::create_directories(p); std::ofstream(p / "TROPHY.TRP", std::ios::binary) << packed({ { "TROPCONF.SFM", conf }, { "TROP.SFM", words }, { "TROP_02.SFM", french } }); };
    game("TEST00001", "<trophy id=\"000\" hidden=\"no\" ttype=\"P\" pid=\"-1\"></trophy><trophy id=\"001\" hidden=\"no\" ttype=\"B\" pid=\"000\"></trophy><trophy id=\"002\" hidden=\"yes\" ttype=\"S\" pid=\"000\"></trophy><trophy id=\"003\" hidden=\"no\" ttype=\"G\" pid=\"000\"></trophy>",
        "<title-name>Test</title-name><trophy id=\"000\"><name>All</name><detail>Everything.</detail></trophy><trophy id=\"001\"><name>Fish &amp; \"Chips\"</name><detail>Eat.\nTwice.</detail></trophy><trophy id=\"002\"><name>Caf\xC3\xA9</name><detail>Find it.</detail></trophy><trophy id=\"003\"><name>Last</name><detail>The end.</detail></trophy>",
        "<trophy id=\"001\"><name>Poisson</name><detail>Mangez.</detail></trophy>");
    paths.user = (dir / "user").generic_string(); paths.disc = (dir / "disc").generic_string(); paths.update = (dir / "none").generic_string(); menus::speak(menus::FRENCH);
    const std::string pipe = "TmxNamesTest-" + std::to_string(GetCurrentProcessId()); const char* old = getenv("RL_SESSION"); const std::string session = old ? old : ""; channel::stop(); _putenv(("RL_SESSION=" + pipe).c_str());
    HANDLE h = CreateNamedPipeA(("\\\\.\\pipe\\" + pipe).c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_TYPE_BYTE | PIPE_NOWAIT, 1, 65536, 65536, 0, nullptr); CHECK(h != INVALID_HANDLE_VALUE); std::string got;
    auto line = [&] { for (int i = 0; i < 1200; i++) { ConnectNamedPipe(h, nullptr); char b[4096]; DWORD n; while (ReadFile(h, b, sizeof b, &n, nullptr) && n) got.append(b, n); if (const size_t e = got.find('\n'); e != std::string::npos) { std::string s = got.substr(0, e); got.erase(0, e + 1); return s; } Sleep(5); } return std::string("nothing"); };
    const u32 id = mem(4), hd = mem(4), id_at = mem(12), sign = mem(160), back = native_descriptor(on_names), top = mem(4); memset(g + id_at, 0, 12); strcpy(text(g, id_at), "TEST00001"); memset(g + sign, 0, 160); L(sceNpTrophyTerm);
    CHECK(!L(sceNpTrophyInit, 0, 0, ~0u, 0) && !L(sceNpTrophyCreateContext, id, id_at, sign, 0) && !L(sceNpTrophyCreateHandle, hd) && !L(sceNpTrophyRegisterContext, rd(id), rd(hd), back, 99, 0)); CHECK(!L(sceNpTrophyUnlockTrophy, rd(id), rd(hd), 2, top));
    CHECK(line().find("{\"t\":\"hello\"") == 0);
    CHECK(line() == "{\"t\":\"native_list\",\"achievements\":[{\"id\":1,\"title\":\"Fish & \\\"Chips\\\"\",\"description\":\"Eat.\\u000aTwice.\",\"gamerscore\":10},{\"id\":2,\"title\":\"Caf\xC3\xA9\",\"description\":\"Find it.\",\"gamerscore\":20},{\"id\":3,\"title\":\"Last\",\"description\":\"The end.\",\"gamerscore\":50}]}");      // right after hello, without the platinum, in the first language whatever the player speaks
    std::string s = line(); if (s.find("\"casual\"") != s.npos) s = line(); CHECK(s.find("{\"t\":\"native\",\"id\":2,") == 0);
    trophies::All own; own.title = "Own"; own.list = { { 1, 'B', false, "First steps", "Do something.", 0, "first" } }; trophies::own_list("OWN00002_00", own); Sleep(80); CHECK(trophies::give(1)); CHECK(line().find("{\"t\":\"event\",\"name\":\"first\"") == 0);      // a list of the port's own goes by events: no names of the console
    channel::stop(); CloseHandle(h); L(sceNpTrophyTerm); _putenv(("RL_SESSION=" + session).c_str()); paths.user = user; paths.disc = disc; paths.update = update; menus::speak(-1); fs::remove_all(dir, e);
}
static Test t("trophynames", trophy_names);
