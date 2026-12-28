// What a start does with TMX_SAVES and TMX_CONTENT, alone (brought_test.py): runtime/src/brought.cpp with the text of a made-up game
#include "rt.h"
#include "brought.h"
#include <cstdarg>
namespace tmx::rt { Paths paths; void log(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); } }
int main() { SetConsoleOutputCP(65001); if (const char* u = getenv("TMX_USER")) tmx::rt::paths.user = u; CreateDirectoryA("build", nullptr); tmx::rt::saves_place(); tmx::rt::content_place(); printf("saves=%s\n", tmx::rt::paths.saves.c_str()); return 0; }
