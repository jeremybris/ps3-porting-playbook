// Which game goes before ordinary programs: the one that somebody looks at, and never a hidden test by itself
#include "test.h"
namespace tmx::rt { bool goes_first(const char* asked, bool hidden, u32 processors); u64 first_thread_ticks(); }
static void first(Ppu&) {
    CHECK(goes_first(nullptr, false, 16) && goes_first("", false, 16)); CHECK(!goes_first(nullptr, false, 8));                 // few processors: the rest of Windows needs them
    CHECK(!goes_first(nullptr, true, 16) && !goes_first("1", true, 16)); CHECK(goes_first("1", false, 4));                      // hidden: not even with 1, or it pushes the player's game aside
    CHECK(!goes_first("0", false, 16) && !goes_first("0", true, 16)); CHECK(goes_first("2", true, 4) && goes_first("2", false, 16));
}
static Test t_first("first", first);
