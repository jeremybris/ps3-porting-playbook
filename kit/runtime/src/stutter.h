// How evenly the pictures come: which one sticks out of those around it, and a line about the last ones for the log. No clock and no game in it, so a test can look at it (tests/small/stutter_test.py)
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
namespace tmx::rt {
struct Pace {
    static constexpr uint64_t PAUSE = 2000000;                         // microseconds: longer is loading and no stutter
    uint64_t last[15]{}; uint32_t n = 0; std::vector<uint32_t> all;
    bool sticks_out(uint64_t took) const {                              // before add(): half as long again as the middle one of the 15 before
        const uint32_t have = std::min(n, 15u); if (have < 5) return true; uint64_t s[15]; std::copy(last, last + have, s); std::nth_element(s, s + have / 2, s + have); return took * 2 > s[have / 2] * 3;
    }
    void add(uint64_t took) { last[n++ % 15] = took; if (took < PAUSE) all.push_back((uint32_t)took); }
    std::string text() {                                                // and begins anew
        if (all.size() < 30) { all.clear(); return ""; } std::sort(all.begin(), all.end()); const size_t c = all.size(); uint64_t sum = 0; for (uint32_t x : all) sum += x; const size_t slow = std::max<size_t>(1, c / 100); uint64_t worst = 0; for (size_t i = c - slow; i < c; i++) worst += all[i];
        char b[200]; snprintf(b, sizeof b, "pace: %zu pictures in %.0f s, %.0f a second; the middle one took %.1f ms, the slowest 1 %% %.1f, the longest %.1f", c, sum / 1e6, c / (sum / 1e6), all[c / 2] / 1000., worst / (double)slow / 1000, all[c - 1] / 1000.); all.clear(); return b;
    }
};
}
