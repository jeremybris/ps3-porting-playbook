// cellOvis: SPU programs of which some pieces share one place in local store and are fetched when they are needed. The program's own code (Sony's, linked into it) adds the place that its table gives for a piece to the address
// that the game hands over, and fetches from there: read in the code of an SPU program. The places are those of the program headers (p_paddr), and pieces that wait have one behind local store (0x40000 and up).
// So the memory that the game provides is an image in which every waiting piece lies at its place; what is below stays empty. That Sony's library asks for as much is concluded, not seen.
#include "rt.h"
namespace tmx::rt {
static const u64 OVIS_BAD = 0xFFFFFFFF80410402ull, OVIS_ALIGN = 0xFFFFFFFF80410410ull; constexpr u32 BEHIND = 0x40000;
static bool each_piece(u32 elf, auto&& f) {                            // false: no SPU program
    const u8* e = g + elf; if (!elf || ld32(e) != 0x7F454C46 || e[4] != 1 || ld16(e + 18) != 23) return false; const u32 at = (u32)ld32(e + 28), n = (u32)ld16(e + 44);
    for (u32 i = 0; i < n; i++) { const u8* p = e + at + 32 * i; if (ld32(p) == 1 && (u32)ld32(p + 12) >= BEHIND) f((u32)ld32(p + 12), elf + (u32)ld32(p + 4), (u32)ld32(p + 16), (u32)ld32(p + 20)); } return true;
}
LIB(cellOvisGetOverlayTableSize) { u32 end = 0; if (!each_piece(A(0), [&](u32 at, u32, u32, u32 size) { end = std::max(end, at + size); }) || !end) return OVIS_BAD; return (end + 127) & ~127u; }      // (program*): bytes. A program without such pieces is an error, which a game takes for "nothing to do"
LIB(cellOvisInitializeOverlayTable) {                                 // (memory*, program*)
    const u32 to = A(0); if (!to) return OVIS_BAD; if (to & 127) return OVIS_ALIGN; u32 n = 0; if (!each_piece(A(1), [&](u32 at, u32 from, u32 stored, u32 size) { memcpy(g + to + at, g + from, stored); memset(g + to + at + stored, 0, size - std::min(stored, size)); n++; }) || !n) return OVIS_BAD;
    log("SPU program at %X: %u pieces that share a place are ready at %X", A(1), n, to); return OK;
}
}
