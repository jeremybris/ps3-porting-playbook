/* See chd.h. Limits as in RPCS3 (Loader/CHD.cpp): blocks up to 16 MB, images up to 64 GB, a table of blocks up to 384 MB. They keep a damaged head from asking for all memory. */
#include "chd.h"
#include "libchdr/include/libchdr/chd.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif
#define NONE UINT32_MAX
struct DiscChd { DiscChdRead read; void* user; uint64_t packed, at, bytes; chd_file* file; uint8_t* block; uint32_t block_bytes, held; };
static uint64_t their_size(void* u) { return ((DiscChd*)u)->packed; }
static size_t their_read(void* to, size_t size, size_t count, void* u) {
    DiscChd* d = u; uint64_t n; if (!size || !count || d->at >= d->packed || count > SIZE_MAX / size) return 0;
    n = (uint64_t)size * count; if (n > d->packed - d->at) n = d->packed - d->at; if (!d->read(d->user, d->at, to, (size_t)n)) return 0; d->at += n; return (size_t)(n / size);
}
static int their_seek(void* u, int64_t by, int from) {
    DiscChd* d = u; const uint64_t base = from == SEEK_SET ? 0 : from == SEEK_CUR ? d->at : d->packed, back = 0 - (uint64_t)by;
    if (by < 0 ? back > base : (uint64_t)by > (uint64_t)INT64_MAX - base) return -1; d->at = by < 0 ? base - back : base + (uint64_t)by; return 0;
}
static int their_close(void* u) { (void)u; return 0; }                   /* the file is the caller's */
static const core_file_callbacks kCalls = { their_size, their_read, their_close, their_seek };
static int right_kind(const chd_header* h) {
    static const uint8_t none[CHD_SHA1_BYTES]; int i;
    if (h->version != 5 || h->unitbytes != 2048 || !h->logicalbytes || h->logicalbytes % 2048 || h->logicalbytes > 64ull << 30 || !h->hunkbytes || h->hunkbytes % 2048 || h->hunkbytes > 16u << 20) return 0;
    if (memcmp(h->parentsha1, none, sizeof none) || (h->logicalbytes - 1) / h->hunkbytes + 1 > (384ull << 20) / 12) return 0;
    for (i = 0; i < 4; i++) switch (h->compression[i]) { case CHD_CODEC_NONE: case CHD_CODEC_ZLIB: case CHD_CODEC_LZMA: case CHD_CODEC_HUFFMAN: case CHD_CODEC_FLAC: case CHD_CODEC_ZSTD: break; default: return 0; } return 1;
}
int disc_chd_is(const void* b, size_t n) { return n >= 8 && !memcmp(b, "MComprHD", 8); }
DiscChd* disc_chd_open(DiscChdRead read, void* user, uint64_t packed, int* why) {
    chd_header h; chd_error e; int w; DiscChd* d = calloc(1, sizeof *d); if (!why) why = &w; *why = DISC_CHD_NO_MEMORY; if (!d) return NULL; d->read = read; d->user = user; d->packed = packed; d->held = NONE;
    memset(&h, 0, sizeof h); e = chd_read_header_core_file_callbacks(&kCalls, d, &h); if (e != CHDERR_NONE || !right_kind(&h)) { *why = e == CHDERR_NONE || e == CHDERR_UNSUPPORTED_VERSION ? DISC_CHD_OTHER_KIND : DISC_CHD_DAMAGED; free(d); return NULL; }
    d->at = 0; e = chd_open_core_file_callbacks(&kCalls, d, CHD_OPEN_READ, NULL, &d->file); if (e != CHDERR_NONE) { *why = e == CHDERR_OUT_OF_MEMORY ? DISC_CHD_NO_MEMORY : DISC_CHD_DAMAGED; free(d); return NULL; }
    d->bytes = h.logicalbytes; d->block_bytes = h.hunkbytes; d->block = malloc(h.hunkbytes); if (!d->block) { disc_chd_close(d); return NULL; } *why = DISC_CHD_RIGHT; return d;
}
uint64_t disc_chd_bytes(const DiscChd* d) { return d->bytes; }
int disc_chd_read(DiscChd* d, uint64_t at, void* to, size_t n) {
    uint8_t* o = to; if (at > d->bytes || n > d->bytes - at) return 0;
    while (n) {
        const uint32_t i = (uint32_t)(at / d->block_bytes), in = (uint32_t)(at % d->block_bytes); const size_t k = n < d->block_bytes - in ? n : d->block_bytes - in;
        if (d->held != i) { d->held = NONE; if (chd_read(d->file, i, d->block) != CHDERR_NONE) return 0; d->held = i; }      /* NONE first: a block that fails has overwritten the one that was held */
        memcpy(o, d->block + in, k); o += k; at += k; n -= k;
    }
    return 1;
}
void disc_chd_close(DiscChd* d) { if (!d) return; if (d->file) chd_close(d->file); free(d->block); free(d); }
#ifndef _WIN32
static int from_file(void* u, uint64_t at, void* to, size_t n) { const int f = (int)(intptr_t)u; while (n) { const ssize_t k = pread(f, to, n, (off_t)at); if (k <= 0) return 0; at += (uint64_t)k; n -= (size_t)k; to = (char*)to + k; } return 1; }
DiscChd* disc_chd_open_file(int file, uint64_t packed, int* why) { return disc_chd_open(from_file, (void*)(intptr_t)file, packed, why); }
#endif
