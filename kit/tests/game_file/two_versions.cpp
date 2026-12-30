// What two_versions_test.py asks: version | update FOLDER | plain FOLDER
#include "../../launcher/src/sources.h"
#include <cstdio>
using namespace tmx; using namespace tmx::ui;
int wmain(int n, wchar_t** a) {
    auto now = [](const char* w) { printf("%s: %s %s %s\n", w, plays_update() ? "update" : "disc", game_file().programs[0].file.c_str(), game_file().update_version.c_str()); }; const std::wstring what = n > 1 ? a[1] : L""; const fs::path p = n > 2 ? a[2] : L"";
    if (what == L"version") { now("first"); play_version(true); now("said update"); play_version(false); now("said disc"); return 0; }
    Decrypted d; Found f = what == L"update" ? check_update(p) : check_decryption(p, &d); printf("%s at: %s| packages %d files %d %s\n%s %s\n", f.ok ? "right" : "wrong", utf8(f.at).c_str(), (int)f.packages.size(), (int)d.files.size(), d.update ? "update" : "disc", f.message.c_str(), f.help.c_str()); return 0;
}
