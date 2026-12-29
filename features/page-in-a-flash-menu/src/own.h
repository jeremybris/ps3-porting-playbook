// Taking over a function of the game: it has to stand in hooks.txt. The original stays callable.
#pragma once
#include "rt.h"
namespace tmx::rt {
struct Own {
    Fn* game = nullptr;                                               // the game's own
    void take(u32 at, Fn* mine) { Fn*& e = g_code[(at - g_code_begin) / 4]; game = e; e = mine; }
    void operator()(Ppu& c, u8* m) const { c.pad0 = 1; game(c, m); }  // pad0: this once not ours
};
}
