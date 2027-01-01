/* Compiled twice: for PowerPC, then translated; and for the host. Every function must give the same number.
   Nothing here may depend on byte order. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
typedef int s32; typedef long long s64; typedef short s16; typedef signed char s8;
#ifdef __powerpc64__
#define API
extern int guest_setjmp(void*); extern void guest_longjmp(void*, int) __attribute__((noreturn)); extern int guest_far(void*, int); extern u64 guest_odd(u64, u64);
typedef struct { _Alignas(16) u8 b[512]; } jbuf;
#else
#include <setjmp.h>
#define API __declspec(dllexport)
#define guest_setjmp(b) setjmp(*(jmp_buf*)(b))
#define guest_longjmp(b, v) longjmp(*(jmp_buf*)(b), v)
#define guest_far(b, v) (2 * (v))
static u64 guest_odd(u64 a, u64 b) {                                   /* what the function of that name in jump.s works out */
    u64 h = a + b, c = h < a, k = ((u32)a ^ 0x5A5A) * 0x100000001ull; h += a + c; if (!((s64)a < (s64)b)) h += 3; if (a > b) h ^= 0x55; h += (a ^ b) + ((a + 7) ^ (b + 9)) + (a & b); h ^= a; h += k; h ^= k; h += b;
    u64 t = a != b ? (a ^ 1) + (b ^ 2) * 3 + (a | b) + ((s64)a > (s64)b ? 7 : 0) : (a ^ 1) - (b ^ 2); t += (s32)a < (s32)b ? 11 : 22; t ^= b; h = h * 31 + t;
    h = h * 31 + (b + 5) * 2 + a; h = h * 31 + (a + 9) * 2 + b; for (int i = 0; i < (int)(a & 7) + 1; i++) h = (h << 1 | h >> 63) + (u64)i; h = h * 31 + (a ^ b * 5); return h * 31 + ((a & 1) ? 101 : 202);
}
typedef struct { _Alignas(16) u8 b[512]; } jbuf;
#endif
#define NOINLINE __attribute__((noinline))
static u64 rnd(u64* s) { *s ^= *s << 13; *s ^= *s >> 7; *s ^= *s << 17; return *s; }
static u64 mix(u64 h, u64 x) { h ^= x; h *= 0x9E3779B97F4A7C15ull; return h ^ h >> 29; }

static NOINLINE u32 crc(const u8* p, u32 n) { u32 c = ~0u; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1)); } return ~c; }
API u64 t_crc(u64 s) { u8 b[300]; for (int i = 0; i < 300; i++) b[i] = (u8)rnd(&s); return crc(b, 300) ^ (u64)crc(b + 3, 100) << 32; }

typedef int (*cmpfn)(const s64*, const s64*);
static int up(const s64* a, const s64* b) { return *a < *b ? -1 : *a > *b; }
static int down(const s64* a, const s64* b) { return up(b, a); }
static volatile u32 asked; static int low(const s64* a, const s64* b) { asked++; u8 x = (u8)*a, y = (u8)*b; return x != y ? x - y : up(a, b); }      /* asked: it needs its own table of addresses, which it finds from r12, the address that it was called by */
static NOINLINE void sort(s64* v, int l, int r, cmpfn f) {
    if (l >= r) return; s64 p = v[(l + r) / 2]; int i = l, j = r;
    while (i <= j) { while (f(&v[i], &p) < 0) i++; while (f(&v[j], &p) > 0) j--; if (i <= j) { s64 t = v[i]; v[i++] = v[j]; v[j--] = t; } }
    sort(v, l, j, f); sort(v, i, r, f);
}
API u64 t_sort(u64 s) { static const cmpfn f[3] = { up, down, low }; s64 v[200]; u64 h = 1; for (int k = 0; k < 3; k++) { for (int i = 0; i < 200; i++) v[i] = (s64)rnd(&s) >> (rnd(&s) & 63); sort(v, 0, 199, f[k]); for (int i = 0; i < 200; i++) h = mix(h, (u64)v[i]); } return h; }

API u64 t_integers(u64 s) {
    u64 h = 0;
    for (int i = 0; i < 400; i++) {
        u64 a = rnd(&s) >> (rnd(&s) & 63), b = (rnd(&s) >> (rnd(&s) & 63)) | 1; s64 c = (s64)rnd(&s) >> (rnd(&s) & 63), d = ((s64)rnd(&s) >> (rnd(&s) & 61)) | 1; if (d == -1) d = 3;
        h = mix(h, a / b); h = mix(h, a % b); h = mix(h, (u64)(c / d)); h = mix(h, (u64)(c % d)); h = mix(h, (u64)((s32)c / ((s32)d == -1 ? 7 : (s32)d | 1 << 4)));
        h = mix(h, a * b); h = mix(h, (u64)(((unsigned __int128)a * b) >> 64)); h = mix(h, (u64)(((__int128)c * d) >> 64)); h = mix(h, (u64)(c >> (b & 63))); h = mix(h, (u64)((s32)c >> (b & 31)));
        unsigned __int128 w = ((unsigned __int128)a << 64 | b) + ((unsigned __int128)(u64)c << 64 | (u64)d); h = mix(h, (u64)(w >> 64)); w = w - ((unsigned __int128)b << 64 | a) ; h = mix(h, (u64)w); h = mix(h, (u64)(w >> 64));
        h = mix(h, (u64)(s64)(s8)a + (u64)(s64)(s16)b + (u16)c + (u8)d); h = mix(h, a ? (u64)__builtin_clzll(a) : 64); h = mix(h, (u32)b ? (u64)__builtin_clz((u32)b) : 32); h = mix(h, (u64)__builtin_ctzll(b << (a & 31)));
        h = mix(h, (a < b) + 2 * (c < d) + 4 * ((u32)a < (u32)b) + 8 * ((s32)c < (s32)d) + 16 * (c == (s32)c)); h = mix(h, a << 7 | a >> 57); h = mix(h, (u32)a << 9 | (u32)a >> 23); h = mix(h, (a & 0xFF00FF) << 12 | (b & 0xFFF));
    }
    return h;
}
static u64 bits(double d) { union { double d; u64 u; } x; x.d = d; return d != d ? 0x7FF8 : x.u; }
static u32 fbits(float d) { union { float d; u32 u; } x; x.d = d; return d != d ? 0x7FC0 : x.u; }
API u64 t_floats(u64 s) {
    u64 h = 0; float m[4][4], v[4] = { 1, 2, 3, 4 }; double acc = 1;
    for (int k = 0; k < 60; k++) {
        for (int i = 0; i < 16; i++) m[i / 4][i % 4] = (float)((s32)rnd(&s) >> 8) / 4194304.0f;
        float r[4]; for (int i = 0; i < 4; i++) r[i] = m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2] + m[i][3] * v[3];
        float n = 0; for (int i = 0; i < 4; i++) n += r[i] * r[i];
        if (n > 1e6f || n < 1e-6f) { r[0] = 1; r[1] = 0.5f; r[2] = 0; r[3] = -2; n = 5.25f; }
        for (int i = 0; i < 4; i++) { v[i] = r[i] / n; h = mix(h, fbits(v[i])); }
        double a = (double)(s64)rnd(&s), b = v[0] < v[1] ? v[2] : -v[3]; acc = acc * 0.75 + a / 3e18 - b; h = mix(h, bits(acc)); h = mix(h, (u64)(s64)(acc * 1e6)); h = mix(h, (u32)(s32)(v[1] * 1000.0f)); h = mix(h, bits(__builtin_fabs(acc)));
        h = mix(h, bits((double)(s32)rnd(&s) * 0.1)); h = mix(h, fbits((float)(s64)rnd(&s))); h = mix(h, acc > b ? 3 : acc == b ? 4 : 5);
    }
    return h;
}
typedef float v4f __attribute__((vector_size(16))); typedef s32 v4i __attribute__((vector_size(16))); typedef u16 v8h __attribute__((vector_size(16))); typedef u8 v16b __attribute__((vector_size(16)));
static NOINLINE v4f cross(v4f a, v4f b) { v4f x = __builtin_shufflevector(a, a, 1, 2, 0, 3), y = __builtin_shufflevector(b, b, 2, 0, 1, 3), p = __builtin_shufflevector(a, a, 2, 0, 1, 3), q = __builtin_shufflevector(b, b, 1, 2, 0, 3); return x * y - p * q; }
API u64 t_vectors(u64 s) {
    u64 h = 0; v4f a = { 1, 2, 3, 4 }, b = { -1, 0.5f, 7, 2 }; v4i n = { 1, 2, 3, 4 }; v8h w = { 1, 2, 3, 4, 5, 6, 7, 8 }; v16b y = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    for (int k = 0; k < 100; k++) {
        v4f c = cross(a, b); v4i lt = c < a; c = (v4f)(((v4i)c & lt) | ((v4i)b & ~lt)); float g = c[0] * c[0] + c[1] * c[1] + 1; c = c * (v4f){ 0.5f, 0.25f, 0.5f, 2 } + (v4f){ g, 1, -1, 0.5f }; if (g > 1e8f) c = (v4f){ 1, 2, 3, 4 }; b = a; a = c;
        n = n * (v4i){ 3, 5, 7, 9 } + __builtin_shufflevector(n, n, 3, 0, 1, 2); n ^= n >> 3; w = w * 77 + (v8h)__builtin_shufflevector(w, w, 7, 6, 5, 4, 3, 2, 1, 0); y = __builtin_shufflevector(y, y + 3, 5, 17, 2, 31, 8, 9, 28, 1, 0, 14, 23, 3, 12, 19, 6, 30); n[k & 3] += (s32)rnd(&s);
        for (int i = 0; i < 4; i++) { h = mix(h, fbits(a[i])); h = mix(h, (u32)n[i]); h = mix(h, w[i * 2] * 65536u + y[i * 3]); }
    }
    return h;
}
static NOINLINE u64 ack(u64 m, u64 n) { return !m ? n + 1 : !n ? ack(m - 1, 1) : ack(m - 1, ack(m, n - 1)); }
static NOINLINE int even(u32 n); static NOINLINE int odd(u32 n) { return n ? even(n - 1) : 0; } static NOINLINE int even(u32 n) { return n ? odd(n - 1) : 1; }
API u64 t_calls(u64 s) { return ack(2, 3 + (s & 7)) * 1000003 + (u64)even((u32)(s & 0x3FFFFF)) + 2 * (u64)odd(1000001); } /* the last two need real tail calls */

struct item { u8 kind; s16 a; u32 b; u64 c; float f; struct item* next; };
API u64 t_structs(u64 s) {
    struct item v[64], *head = 0; for (int i = 0; i < 64; i++) { struct item x = { (u8)(rnd(&s) % 7), (s16)rnd(&s), (u32)rnd(&s), rnd(&s), (float)(s16)rnd(&s), head }; v[i] = x; if (x.a & 1) head = &v[i]; }
    u64 h = 0; for (struct item* p = head; p; p = p->next) switch (p->kind) { case 0: h = mix(h, p->b); break; case 1: h ^= p->c; break; case 2: h += (u64)p->a; case 3: h = mix(h, fbits(p->f)); break; case 4: p->b++; h = mix(h, p->b); break; case 5: h = h << 5 | h >> 59; break; default: h--; }
    return h;
}
static jbuf jb1, jb2; static u64 trail;
static NOINLINE void deep(int n, u64 s) { volatile u64 pad[9]; pad[n % 9] = s; trail = mix(trail, (u64)n); if (!n) guest_longjmp(s & 1 ? &jb1 : &jb2, (int)(s & 255) + 1); deep(n - 1, s); trail += pad[n % 9]; }
API u64 t_jumps(u64 s) {
    volatile u64 h = s; trail = 0; volatile int round = 0; int r = guest_setjmp(&jb1); if (r) h = mix(h, (u64)r);
    while (round < 20) { round++; int q = guest_setjmp(&jb2); if (q) { h = mix(h, (u64)q + 7); continue; } deep(round * 3, rnd(&s) ^ (u64)round); }
    return mix(h, trail);
}
API u64 t_farjumps(u64 s) { u64 h = s; for (int i = 0; i < 20; i++) h = mix(h, (u64)guest_far(i & 1 ? &jb1 : &jb2, (int)(rnd(&s) & 0xFFFF) + 1)); return h; }        /* the mark is set over a stub (jump.s); r30 has to be the one from the mark, not the 0 from after it */

/* For a translator that keeps short-lived registers to itself (ppu.exe --scratch): comparisons, carries, the counter and pointers with calls in between */
typedef __builtin_va_list va_list;
static u64 state;
static NOINLINE int less(u64 a, u64 b) { state = mix(state, a - b); return a < b; }
static NOINLINE int flags(u64 a, u64 b, s64 c, double x, double y) {  /* a comparison before the call is asked after it, and the other way round */
    int r = 0, k = a < b, q = x < y; if (less(b, a)) r |= 1; if (k) r |= 2; if (less(a ^ 1, b) && !q) r |= 4; if (c < 0 || less((u64)c, a)) r |= 8; if (q ? less(a, (u64)c) : k) r |= 16; if (x == y || !less(b, (u64)c)) r |= 32; return k == q ? r : r * 3; }
static NOINLINE u64 add_all(u64* to, const u64* from, int n, u64 c) { for (int i = 0; i < n; i++) { unsigned __int128 w = (unsigned __int128)to[i] + from[i] + c; to[i] = (u64)w; c = (u64)(w >> 64); } return c; }
static NOINLINE u64 add_four(u64* to, const u64* from) { u64 c = 0, d; for (int i = 0; i < 4; i++) { u64 x; d = __builtin_add_overflow(to[i], from[i], &x); d |= __builtin_add_overflow(x, c, &to[i]); c = d; } unsigned __int128 a = (unsigned __int128)to[0] << 64 | to[1], b = (unsigned __int128)to[2] << 64 | to[3]; if (c) a -= b; else a = -a; to[0] = (u64)a; to[1] = (u64)(a >> 64); return c; }
typedef u64 (*stepfn)(u64, u64); static u64 s_add(u64 a, u64 b) { return a + b; } static u64 s_loop(u64 a, u64 b) { for (u32 i = 0; i < (b & 15) + 2; i++) a = (a ^ state) * 3 + i; return a; } static u64 s_two(u64 a, u64 b);
static u64 s_count(u64 a, u64 b) { static u8 t[64]; u64 h = a; for (int i = 0; i < 64; i++) t[i] = (u8)(a >> (i & 7)); for (int i = 0; i < 64; i++) h += t[i] * (b | 1); return h; }
static const stepfn volatile steps[4] = { s_add, s_loop, s_two, s_count };
static NOINLINE u64 s_tail(u64 a, u64 b, u32 k) { if (b & 32) return steps[k & 1](b, a); if (b & 64) return s_loop(a, k); return steps[3](a, b); }      /* ends in a jump to another function, through a pointer and not */
static u64 s_two(u64 a, u64 b) { return s_tail(a, b >> 2, (u32)b); }
static NOINLINE u64 each(u64 a, u32 n, stepfn f) { u64 h = a; for (u32 i = 0; i < n; i++) { h = f(h, a + i); if (h & 1) h = mix(h, i); } return h; }
static NOINLINE double many(int n, ...) { va_list v; __builtin_va_start(v, n); double d = 0; for (int i = 0; i < n; i++) { if (i % 3 == 2) d += (double)__builtin_va_arg(v, int); else if (i % 3) d -= __builtin_va_arg(v, double); else d += (double)(__builtin_va_arg(v, s64) >> 20); } __builtin_va_end(v); return d; }
static jbuf jb3; static u64 s_throw(u64 a, u64 b) { if ((a & 3) == 3) guest_longjmp(&jb3, (int)(b & 63) + 1); return a * 5 + b; }
API u64 t_scratch(u64 s) {
    u64 h = s; state = s; u64 x[9], y[9]; stepfn f[2] = { steps[1], s_throw };
    for (int k = 0; k < 30; k++) {
        u64 a = rnd(&s) >> (rnd(&s) & 63), b = rnd(&s) >> (rnd(&s) & 63); h = mix(h, (u64)flags(a, k & 3 ? b : a, (s64)rnd(&s) >> (rnd(&s) & 63), (double)(s32)a, k & 1 ? (double)(s32)b : (double)(s32)a)); h = mix(h, state);
        for (int i = 0; i < 9; i++) x[i] = rnd(&s) | (k & 1 ? ~0ull << i * 7 : 0), y[i] = k & 2 ? ~x[i] : rnd(&s); h = mix(h, add_all(x, y, 9, k & 1)); h = mix(h, add_four(x + 1, y + 3)); for (int i = 0; i < 9; i++) h = mix(h, x[i]);
        h = each(h, (u32)(a & 7) + 1, steps[k & 3]); h = mix(h, s_tail(a, b, (u32)k)); h = mix(h, bits(many(3 + k % 9, (s64)a, 1.5 * k, k, (s64)b, 0.25 * k, -k, (s64)h, 3.0, 7, (s64)a, 9.0, k)));
        h = mix(h, guest_odd(a, k % 5 ? b : a));
    }
    volatile u64 g = h; volatile int i = 0; int r = guest_setjmp(&jb3); if (r) g = mix(g, (u64)r); while (i < 12) { i++; g = mix(g, each(g, 3, f[i & 1])); g = mix(g, steps[i & 3](g, (u64)i)); } return mix(g, state);      /* out of a function that was called through a pointer, over its caller; and a call through a pointer from a function that works in memory */
}
