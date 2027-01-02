// names --check PLACE: what the setup says about this image or folder (check_disc). Else
// Prints what Image (launcher/src/sources.cpp) finds in a disc image: names IMAGE. One line for each file, or why it cannot be opened. See disc_names_test.py
#include "sources.h"
#include "finder.h"
#include <cstdio>
int wmain(int n, wchar_t** a) {
    if (n == 3 && !wcscmp(a[1], L"--check")) { auto f = tmx::ui::check_disc(a[2]); printf("%s %s%s\n", f.ok && !f.lacks ? "yes" : f.ok == f.lacks ? "both" : "no", f.message.c_str(), f.ok || f.help.empty() ? "" : (" HELP " + f.help).c_str()); return 0; }
    if (n == 3 && !wcscmp(a[1], L"--find")) { const auto l = tmx::ui::look_through(a[2], {}); printf("%s|%d|%zu|%s\n", l.game.at.filename().string().c_str(), l.game.found.missing, l.game.others.size(), l.game.more.c_str()); return 0; }      // which of several copies the setup takes: folder, files that are missing, how many more it offers, advice
    if (n < 2) return 2; tmx::ui::Image i; if (!i.open(a[1])) { printf("NOT OPENED: %s\n", i.error.c_str()); return 0; }
    printf("end %llu\n", (unsigned long long)i.end); for (auto& f : i.files) { std::string b((size_t)f.bytes, 0); const bool ok = i.read(f, 0, b.data(), b.size()); printf("%s|%llu|%s\n", f.path.c_str(), (unsigned long long)f.bytes, ok ? b.c_str() : "NOT READ"); } return 0;
}
