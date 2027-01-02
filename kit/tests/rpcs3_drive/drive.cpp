// What rpcs3_drive_test.py asks: drive PATH | disc PATH | find RPCS3.EXE ... | licence PROGRAM PLACE
#include "../../launcher/src/sources.h"
#include "../../runtime/src/rpcs3_drive.h"
#include <cstdio>
#include <windows.h>
using namespace tmx; using namespace tmx::ui;
int wmain(int n, wchar_t** a) {
    SetConsoleOutputCP(65001); const std::wstring what = n > 1 ? a[1] : L""; const fs::path p = n > 2 ? a[2] : L"";
    if (what == L"find") { std::vector<fs::path> v; for (int i = 2; i < n; i++) v.push_back(a[i]); printf("%s|\n", utf8(find_drive(v)).c_str()); return 0; }
    if (what == L"licence") { const std::string c = rt::program_content(p); printf("%s|%s|\n", c.c_str(), n > 3 ? utf8(rt::find_licence(a[3], c)).c_str() : ""); return 0; }
    const Found f = what == L"disc" ? check_disc(p) : check_drive(p); const Drive d = look_at_drive(drive_at(p));
    printf("%s%s at: %s| %s | %s | game %d update %s fits %d content %d licences %d any %d\n", f.ok ? "right" : "wrong", f.warning ? ", but" : "", utf8(f.at).c_str(), f.message.c_str(), f.help.c_str(), d.game, d.update.c_str(), d.fits, d.content, d.licences, d.any()); return 0;
}
