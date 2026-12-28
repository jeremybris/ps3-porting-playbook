// Tiled areas of main memory. The console's chip can lay a picture out in tiles (cellGcmSetTileInfo, cellGcmBindTile): whoever reads or writes it through the chip sees rows, but the bytes stand in another order. For graphics memory
// that only made the chip faster. For main memory it counts: a game that lets its SPUs read a picture there reads the bytes as they stand, and what the SPUs write is read by the chip in that order again.
// The order (from the description of the chip's memory by the envytools project and from RPCS3, which found the same; seen here in a game whose SPUs shade blocks of 64 x 64 pixels): a tile is 256 bytes wide and 64 lines high, 16 KB in
// one piece. Four tiles that follow each other in a row lie in the same 64 KB, in an order that turns by one from each row of tiles to the next. Inside a tile the unit is 32 bytes.
#pragma once
#include "gpu.h"
#include <atomic>
#include <cstring>
#include <immintrin.h>
namespace tmx::rt::gpu {
struct Tile {
    std::atomic<bool> on{ false }; u32 from = 0, to = 0, pitch = 0, bank = 0;      // the chip's offsets of main memory
    u32 across() const { return pitch / 256; }                                     // tiles beside each other
    u32 unit() const { return across() % 4 ? to - from : pitch * 64; }             // the least that stands in one piece both ways: a row of tiles, if its groups of four fit
    static u32 inside(u32 line, u32 x32, u32 odd) {                                // line 0..63, x32: which 32 bytes of the 256; odd: the tile's number is odd
        u32 a = (line & 3) << 5 | ((line >> 2 ^ x32 >> 1) & 1) << 7 | x32 << 8 | (line >> 3) << 11; a ^= ((a >> 12 ^ odd) & 1) << 9; a ^= (a >> 11 & 1) << 10; return a;
    }
    u32 start(u32 x, u32 y) const {                                                // where the tile x, y of the area begins, from the area's first byte
        const u32 n = across(), first = from >> 14, number = y * n + x + first; u32 power = 1, k = number & 3; while (n % (power * 2) == 0 && power < 4) power *= 2;
        if (power == 2) k = (k + (y & 1) * 2) & 3; if (power > 1) k = ((k == 1 ? 2 : k == 2 ? 1 : k) + y) & 3;      // power 1: a pitch of an odd number of tiles (from RPCS3, not seen here)
        return ((number >> 2) << 16 | ((k + bank) & 3) << 14) - from;
    }
    template <class F> void each(u32 at, u32 size, F f) const {                    // the bytes at..at + size in rows, both from the area's first byte: f(where they stand, which byte of the rows it is, how many)
        const u32 n = across(); for (u32 end = at + size; at < end;) {
            const u32 line = at / pitch, x = at % pitch, in = x & 255, many = std::min({ 256 - in, end - at, pitch - x }), tile = start(x >> 8, line >> 6), odd = (line >> 6) * n + (x >> 8) + (from >> 14) & 1;
            for (u32 k = 0; k < many;) { const u32 b = in + k, m = std::min(32 - (b & 31), many - k); f(tile + inside(line & 63, b >> 5, odd) + (b & 31), at + k, m); k += m; } at += many;
        }
    }
    // The same for an area that lies in one piece at `area` on this PC: all of it at once, 32 bytes a step. A game sends 10 to 30 MB a picture through here
    template <bool kOut> void copy(u8* area, u32 at, u8* rows, u32 size) const {
        static const auto table = [] { struct { u16 at[2][64][8]; } t; for (u32 o = 0; o < 2; o++) for (u32 l = 0; l < 64; l++) for (u32 x = 0; x < 8; x++) t.at[o][l][x] = (u16)inside(l, x, o); return t; }();
        const u32 n = across(), all = to - from; for (u32 end = at + size; at < end;) {
            const u32 line = at / pitch, x = at % pitch, in = x & 255, many = std::min({ 256 - in, end - at, pitch - x }), begin = start(x >> 8, line >> 6), odd = (line >> 6) * n + (x >> 8) + (from >> 14) & 1; const u16* where = table.at[odd][line & 63]; u8* tile = area + begin;
            if (many == 256 && (u64)begin + 0x4000 <= all) for (u32 k = 0; k < 8; k++) { __m256i *a = (__m256i*)(tile + where[k]), *b = (__m256i*)(rows + k * 32); if (kOut) _mm256_storeu_si256(b, _mm256_loadu_si256(a)); else _mm256_storeu_si256(a, _mm256_loadu_si256(b)); }
            else for (u32 k = 0; k < many;) { const u32 b = in + k, m = std::min(32 - (b & 31), many - k), stands = begin + where[b >> 5] + (b & 31); if (stands < all) { if (kOut) memcpy(rows + k, area + stands, m); else memcpy(area + stands, rows + k, m); } else if (kOut) memset(rows + k, 0, m); k += m; }
            at += many; rows += many;
        }
    }
};
struct Tiles {
    static constexpr u32 kMost = 15; Tile tile[kMost]; std::atomic<u32> bound{ 0 };
    void set(u32 i, bool main, u32 offset, u32 size, u32 pitch, u32 bank) { if (i >= kMost) return; const bool was = tile[i].on; bind(i, false); Tile& t = tile[i]; t.from = offset; t.to = main && pitch && !(pitch & 255) ? offset + size : offset; t.pitch = pitch; t.bank = bank; if (was) bind(i, true); }
    void bind(u32 i, bool on) { if (i >= kMost) return; on = on && tile[i].to > tile[i].from; if (tile[i].on.exchange(on) != on) { if (on) bound++; else bound--; } }
    const Tile* first(u32 offset, u64 end) const {                                 // the first area that offset..end touches
        const Tile* f = nullptr; if (bound) for (auto& t : tile) if (t.on && t.from < end && t.to > offset && (!f || t.from < f->from)) f = &t; return f;
    }
    template <class P, class T> void split(u32 offset, u32 size, P plain, T tiled) const {      // plain(offset, bytes); tiled(area, offset, bytes): in order, the whole of it
        for (u64 at = offset, end = (u64)offset + size; at < end;) { const Tile* t = first((u32)at, end); const u64 stop = !t ? end : t->from > at ? t->from : std::min<u64>(end, t->to); if (t && t->from <= at) tiled(*t, (u32)at, (u32)(stop - at)); else plain((u32)at, (u32)(stop - at)); at = stop; }
    }
};
}
