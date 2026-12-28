// A game gives pictures to the console's album: each becomes a file beside the saved games, under a name that Windows takes, and never over an older one
#include "test.h"
#include "dialogs.h"
#include <filesystem>
#include <fstream>
namespace fs = std::filesystem;
static std::vector<std::pair<u32, u32>> told; static u64 on_photo(Ppu& c, u8*) { told.push_back({ (u32)c.r[3], (u32)c.r[4] }); return 0; }
static void photos(Ppu& c) {
    const u32 f = native_descriptor(on_photo), p = mem(16); const std::string was = paths.saves; const fs::path to = fs::path(paths.user) / "album place"; std::error_code e; fs::remove_all(to, e); fs::create_directories(to); paths.saves = to.string();
    std::wstring w; CHECK(!host_path("/dev_hdd0/game/PHOTOTEST", true, w)); fs::create_directories(w); auto put = [&](const char* n, const std::string& b) { std::ofstream(fs::path(w) / n, std::ios::binary) << b; }; const std::string png("\x89PNG one", 8), jpg("\xFF\xD8\xFF\xE0 two", 8);
    put("a.png", png); put("b.dat", jpg); put("c.png", "text"); auto slurp = [&](const char* n) { std::ifstream i(to / "photos" / fs::path((const char8_t*)n), std::ios::binary); return std::string(std::istreambuf_iterator<char>(i), {}); };
    auto give = [&](const char* file, const char* title) { memset(g + p, 0, 16); if (title) st32(g + p, str(title)); return L(cellPhotoExportFromFile, str("/dev_hdd0/game/PHOTOTEST"), str(file), p, f, 7); };
    auto heard = [&](u32 result, u32 user) { const bool early = !told.empty(); L(cellSysutilCheckCallback); const bool ok = !early && told.size() == 1 && told[0] == std::pair{ result, user }; told.clear(); return ok; };
    constexpr u64 BUSY_ = 0xFFFFFFFF8002C201ull, PARAM = 0xFFFFFFFF8002C203ull, CLOSED = 0xFFFFFFFF8002C20Aull;
    CHECK(give("a.png", "x") == CLOSED); CHECK(L(cellPhotoExportFinalize, f, 1) == CLOSED); CHECK(L(cellPhotoExportInitialize, 0, 0, 0, 0) == PARAM); CHECK(!L(cellPhotoExportInitialize, 0, 0, f, 5)); CHECK(give("a.png", "x") == BUSY_); CHECK(heard(0, 5)); CHECK(L(cellPhotoExportInitialize, 0, 0, f, 5) == BUSY_);
    CHECK(!give("a.png", "Lion: \"at\" 5/6?")); CHECK(L(cellPhotoExportFinalize, f, 1) == BUSY_); CHECK(heard(0, 7)); CHECK(slurp("Photo Lion_ _at_ 5_6_.png") == png);
    CHECK(!give("b.dat", "Lion: \"at\" 5/6?")); CHECK(heard(0, 7)); CHECK(slurp("Photo Lion_ _at_ 5_6_.jpg") == jpg);                     // the kind comes from what is in it
    put("a.png", png + "2"); CHECK(!give("a.png", "Lion: \"at\" 5/6?")); CHECK(heard(0, 7)); CHECK(slurp("Photo Lion_ _at_ 5_6_.png") == png); CHECK(slurp("Photo Lion_ _at_ 5_6_ (2).png") == png + "2");
    CHECK(!give("a.png", "..\\..\\up")); CHECK(heard(0, 7)); CHECK(slurp("Photo .._.._up.png") == png + "2"); CHECK(!give("a.png", nullptr)); CHECK(heard(0, 7)); CHECK(slurp("Photo.png") == png + "2");
    std::string many; for (int i = 0; i < 40; i++) many += "\xC3\xA9"; CHECK(!give("a.png", ("x" + many).c_str())); CHECK(heard(0, 7)); std::string cut = "Photo x"; for (int i = 0; i < 29; i++) cut += "\xC3\xA9"; CHECK(slurp((cut + ".png").c_str()) == png + "2");      // no half letter
    CHECK(!give("c.png", "no")); CHECK(heard(0x8002C204, 7)); CHECK(!give("none.png", "no")); CHECK(heard(0x8002C204, 7)); u32 n = 0; for (auto& i : fs::directory_iterator(to / "photos")) { (void)i; n++; } CHECK(n == 6);
    CHECK(!L(cellPhotoExportFinalize, f, 9)); CHECK(heard(0, 9)); CHECK(give("a.png", "x") == CLOSED);
    paths.saves = was; fs::remove_all(to, e); fs::remove_all(w, e);
}
static Test t_photos("photos", photos);
