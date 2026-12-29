// packed_test.py's program:   packed FOLDER ENDING...  what is found in the packed files below a folder    packed --pieces FILE  a stream unpacked piece by piece: size, a sum over it, in how many pieces    packed --enough FILE  the same, told to stop after the first piece
#include "programs.h"
#include <cstdio>
#include <cstring>
using namespace tmx::rt; using namespace tmx::rt::gpu;
static unsigned long long fnv(unsigned long long h, const u8* p, size_t n) { while (n--) h = (h ^ *p++) * 1099511628211ull; return h; }
int main(int n, char** v) {
    if (!strncmp(v[1], "--", 2)) {
        FILE* f = fopen(v[2], "rb"); std::vector<u8> d(64 << 20); d.resize(fread(d.data(), 1, d.size(), f)); fclose(f); unsigned long long h = 14695981039346656037ull; size_t all = 0; u32 pieces = 0;
        std::vector<u8> tight(d); bool ok = inflate_pieces(tight.data(), tight.size(), [&](const u8* p, size_t k) { h = fnv(h, p, k); all += k; pieces++; return strcmp(v[1], "--enough") != 0; }); printf("%s %zu %016llx %u\n", ok ? "right" : "wrong", all, h, pieces); return 0;
    }
    std::vector<std::string> ends(v + 2, v + n); Found f = find_programs({}, { v[1] }, 3, {}, ends); for (auto& p : f.programs) printf("%s %zu %016llx\n", p.fragment ? "fragment" : "vertex", p.text.size(), fnv(14695981039346656037ull, p.text.data(), p.text.size())); for (auto& x : f.trouble) printf("trouble %s\n", x.c_str()); printf("files %u\n", f.files); return 0;
}
