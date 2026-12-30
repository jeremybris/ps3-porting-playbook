// console_write: a text with its length and no zero at the end. What follows it in memory does not belong to it, and a line that comes in two pieces is one line of the log
#include "test.h"
#include <io.h>
static void console(Ppu& c) {
    char path[MAX_PATH]; GetTempPathA(MAX_PATH, path); const std::string file = std::string(path) + "tmx_console_" + std::to_string(GetCurrentProcessId()) + ".txt"; FILE* f = fopen(file.c_str(), "w+b"); CHECK(f); if (!f) return;
    const u32 a = str("one line\nand haNOT THIS"), b = str("lf\nNOR THIS"); fflush(stdout); const int was = _dup(1); _dup2(_fileno(f), 1); const u64 r = L(console_write, a, 15) | L(console_write, b, 3); fflush(stdout); _dup2(was, 1); _close(was);
    std::string t(4096, 0); fseek(f, 0, SEEK_SET); t.resize(fread(t.data(), 1, t.size(), f)); fclose(f); remove(file.c_str());
    CHECK(!r); CHECK(t.find("GAME: one line\n") != t.npos && t.find("GAME: and half\n") != t.npos); CHECK(t.find("THIS") == t.npos);
}
static Test t1("console", console);
