"""A `switch` of the compiler in SPU code (switches() in tools/spu/translate.py): python tests/spu/switch_test.py [--mutate]        no game; a compiler, about a minute; --mutate: some more
A made-up module calls a function with a switch of six cases; linked for its place, and as one that can be loaded anywhere, whose table holds distances. Its text: the jump goes straight to the cases, and the caller keeps what the
function does not touch. Then it runs against the interpreter: every number, also greater ones, every place that can be entered, the table as it is and overwritten: with other cases, places inside a case, nonsense, the caller's own return address.
A third one waits in a loop through a switch until another thread stores a number: the compiler must not go on with the number it read before."""
import json, os, re, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
K = Path(__file__).resolve().parents[2]; sys.path[:0] = [str(K / 'tools'), str(K / 'tests/spu')]; import where; from fuzz import enc
AT = 0x4000; CASES = 6; STOP = 0x3FFE
MUTANTS = [('the switch is not recognised', "os.environ.get('TMX_SPU_TABLES') != '0'", 'False'),
           ('a jump to an unknown place leaves registers behind', "{s.back(d0)}{more}return to; }}", "{s.back(d0 & ~(1 << 8))}{more}return to; }}"),
           ('an unknown place counts as the first case', "const u32 to = s{i.a} & 0x3FFFC;')", "u32 to = s{i.a} & 0x3FFFC; if (to & 4) to = 0x{p.two[a][0][0]:X};')"),
           ('the place of a program that can be loaded anywhere is forgotten', """o.append(f'if (to{" - B" if p.pic else ""} ==""", "o.append(f'if (to =="),
           ('one case too few', 'for v in range(n + 1)]; to', 'for v in range(n)]; to'),
           ('a loop through a switch does not read local store anew', "'' if s.closely else 'SPU_SYNC(ls); '", "''")]
def image(pic):  # -> bytes, {label: address}
    w = [enc('ila', 2, i=1 + k) for k in range(4)] + [0x40, 0, 0, 0x40, 0xC0DEC0DE, 4, AT, 4] + [0] * 4; at = {}; fix = []
    def put(op, *a, **k): w.append(enc(op, *a, **k))
    def to(op, t, l): fix.append((len(w), op, t, l)); w.append(0)
    def label(l): at[l] = len(w)
    put('ori', 79, 0, i=0); [put('ai', r, 3, i=r) for r in (4, 5, 6, 20, 21, 22, 23, 85, 86)]; to('brsl', 0, 'f'); label('back'); [put('a', 7, 7, r) for r in (4, 20, 21, 22, 23, 85, 86)]; put('ori', 0, 79, i=0); put('bi', 0, 0); w.extend([STOP] * 2)
    label('f'); put('ai', 8, 3, i=1); to('ila', 30, 'table')
    if pic: put('brsl', 29, i=1); label('here'); to('ila', 28, 'here'); put('sf', 29, 28, 29); put('a', 30, 30, 29)
    put('clgti', 31, 3, i=CASES - 1); put('shli', 32, 3, i=2); put('a', 33, 32, 30); put('lqx', 34, 30, 32); put('rotqby', 34, 34, 33); pic and put('a', 34, 34, 30); to('brnz', 31, 'else'); put('bi', 0, 34)
    for k in range(CASES):
        label(f'c{k}'); put('ai', 4, 4, i=k + 1); put('mpyi', 5, 4, i=3); k == 2 and put('ai', 6, 5, i=9); k == 4 and put('bi', 0, 0)      # the last three differ: one returns, one falls into the next, one ends in front of the exit
        if k not in (3, 4): to('br', 0, 'out')
    label('else'); put('il', 4, i=-1); label('out'); put('ai', 8, 8, i=5); put('bi', 0, 0); w.extend([0x40200000] * (-len(w) % 4)); label('table'); w.extend(AT * (not pic) + 4 * at[f'c{k}'] - (4 * at['table'] if pic else 0) & 0xFFFFFFFF for k in (*range(CASES), 0, 0))
    for n, op, t, l in fix: w[n] = enc(op, t, i=AT + 4 * at[l] if op == 'ila' else at[l] - n)
    w[5] = 4 * len(w); return struct.pack(f'>{len(w)}I', *w), {l: AT + 4 * n for l, n in at.items()}
def waiting():  # the case that stores stands between the loop's head and its end, so that polls does not see a loop that only waits
    w = [enc('ila', 2, i=1 + k) for k in range(4)] + [0x40, 0, 0, 0x40, 0xC0DEC0DE, 4, AT, 4] + [0] * 4; at = {}; fix = []
    def put(op, *a, **k): w.append(enc(op, *a, **k))
    def to(op, t, l): fix.append((len(w), op, t, l)); w.append(0)
    to('ila', 30, 'table'); to('ila', 10, 'flag'); at['head'] = len(w); put('lqd', 3, 10, i=0); put('clgti', 31, 3, i=3); put('shli', 32, 3, i=2); put('a', 33, 32, 30); put('lqx', 34, 30, 32); put('rotqby', 34, 34, 33); to('brnz', 31, 'else'); put('bi', 0, 34)
    at['c0'] = len(w); put('ai', 5, 5, i=1); put('stqd', 5, 10, i=1); to('br', 0, 'head'); at['c1'] = len(w); to('br', 0, 'head'); at['c2'] = len(w); put('ai', 5, 5, i=1); put('ai', 6, 5, i=1); to('br', 0, 'head'); at['c3'] = len(w); put('il', 7, i=3)
    at['else'] = len(w); put('bi', 0, 0); w.extend([0x40200000] * (-len(w) % 4)); at['table'] = len(w); w.extend(AT + 4 * at[f'c{k}'] for k in range(4)); at['flag'] = len(w); w.extend([0] * 8)
    for n, op, t, l in fix: w[n] = enc(op, t, i=AT + 4 * at[l] if op == 'ila' else at[l] - n)
    w[5] = 4 * len(w); return struct.pack(f'>{len(w)}I', *w), {l: AT + 4 * n for l, n in at.items()}
HARNESS = r"""#include <tmx/spu.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "where.h"
using namespace tmx; namespace tmx { u32 spu_read_channel(Spu&, u8*, u32) { exit(4); } u32 spu_channel_count(Spu&, u8*, u32) { exit(4); } void spu_write_channel(Spu&, u8*, u32, u32) { exit(4); } u32 spu_stop(Spu&, u8*, u32, u32) { return kSpuExit; } void spu_bad(Spu&, u32, const char*) { throw 1; } bool spu_event_due(Spu&, bool) { return false; } void spu_command(Spu&, u8*, u32) { exit(4); } }
int main() { alignas(64) static u8 ls[2][0x40000]; static u8 file[0x1000]; static Spu c[2]; const SpuProgram& p = *kSpuList[0]; FILE* f = fopen("spu/m.bin", "rb"); const size_t size = fread(file, 1, sizeof file, f); spu::enter_spu_float_mode(); u32 bad = 0, runs = 0, left = 0, plain = 0;
    for (u32 bias = 0; bias <= (kPic ? 0x8000u : 0u); bias += 0x1230) for (u32 how = 0; how < 5; how++) for (u32 pc = p.lo; pc < p.hi; pc += 4) if (pc == p.entry || spu_find(p, 0, pc)) for (u32 n = 0; n < kCases + 3; n++) { u32 end[2]; if (pc >= kTable) continue;
        for (u32 k = 0; k < 2; k++) { memset(ls[k], 0, sizeof ls[k]); memcpy(ls[k] + 0x4000 + bias, file, size); u8* t = ls[k] + kTable + bias; const u32 zero = kPic ? kTable : 0;
            for (u32 x = 0; x < kCases; x++) { const u32 was = (u32)ld32(file + kTable - 0x4000 + 4 * x); st32(t + 4 * x, how == 0 ? was : how == 1 ? (u32)ld32(file + kTable - 0x4000 + 4 * ((x + 2) % kCases)) : how == 2 ? was + 4 : how == 3 ? kBack - zero : 0x20000 + 16 * x - zero); }      // 3: the caller's own return address, 4: where nothing stands but a stop (00000000)
            Spu& s = c[k]; memset(&s, 0, sizeof s); s.ls = ls[k]; if (!k) spu_load(s, &p, bias); for (u32 r = 0; r < 128; r++) s.r[r] = _mm_set_epi32((int)(r * 0x01010101), (int)r, (int)(r * 77), 1); s.r[3] = _mm_set_epi32((int)n, 5, 6, 7); if (pc != p.entry) { s.r[0] = _mm_set_epi32(0x3FF00, 0, 0, 0); s.r[79] = s.r[0]; s.r[34] = _mm_set_epi32((int)(kFirst - zero + (kPic ? 0 : bias)), 0, 0, 0); s.r[30] = _mm_set_epi32((int)kTable, 0, 0, 0); s.r[29] = _mm_set_epi32((int)(pc + bias), 0, 0, 0); } else s.r[0] = _mm_set_epi32(0x3FF00, 0, 0, 0);
            end[k] = spu_run(s, ls[k], pc + bias, 0x3FF00); }
        runs++; left += c[0].interpreted != 0; plain += how < 2 && c[0].interpreted; if (end[0] != end[1] || memcmp(c[0].r, c[1].r, sizeof c[0].r) || memcmp(ls[0], ls[1], sizeof ls[0])) if (!bad++) { u32 r = 0; while (r < 127 && !memcmp(&c[0].r[r], &c[1].r[r], 16)) r++; printf("from %X, loaded at %X, table %u, number %u: ends at %X, not %X; r%u\n", pc, bias, how, n, end[0], end[1], r); } }
    printf("%u runs, %u different, %u interpreted in part, %u of them without need\n", runs, bad, left, plain); return bad || plain || !left; }
"""
WAIT = HARNESS.split('int main()')[0] + r"""#include <chrono>
#include <thread>
int main() { alignas(64) static u8 ls[0x40000]; static Spu s; static volatile bool done; const SpuProgram& p = *kSpuList[0]; FILE* f = fopen("spu/m.bin", "rb"); fread(ls + 0x4000, 1, 0x1000, f); s.ls = ls; spu_load(s, &p, 0);
    for (u32 first = 0; first < 3; first++) { s.r[0] = _mm_set_epi32(0x3FF00, 0, 0, 0); st32(ls + kFlag, first); done = false; std::thread([&] { spu::enter_spu_float_mode(); spu_run(s, ls, p.entry, 0x3FF00); done = true; }).detach(); std::this_thread::sleep_for(std::chrono::milliseconds(50)); if (done) { printf("case %u does not wait\n", first); return 1; }
        *(volatile u32*)(ls + kFlag) = _byteswap_ulong(3); for (u32 k = 0; k < 500 && !done; k++) std::this_thread::sleep_for(std::chrono::milliseconds(10)); if (!done) { printf("waits for ever in case %u\n", first); fflush(stdout); _exit(1); } }
    printf("ends from every case that waits"); fflush(stdout); _exit(0); }
"""
def check(T, translator, env={}):  # -> [(right?, what)]
    o = []; T.mkdir(parents=True, exist_ok=True); jobs = []
    for pic in (False, True, None):                                           # None: the one that waits
        t = T / {False: 'fixed', True: 'anywhere', None: 'waits'}[pic]; d = t / 'spu'; d.mkdir(parents=True, exist_ok=True); b, at = waiting() if pic is None else image(pic); (d / 'm.bin').write_bytes(b); name = {False: 'a module at its place: ', True: 'one that can be loaded anywhere: ', None: 'a loop that waits: '}[pic]
        json.dump(dict(programs=[dict(kind='module', file=0, va=0x100000, size=len(b), entry=AT + 0x40, image='m.bin', anywhere=bool(pic), loads=[dict(at=AT, file=0, bytes=len(b), memory=len(b), code=True)])]), open(d / 'index.json', 'w'))
        r = subprocess.run([sys.executable, '-B', str(translator), str(d), str(t / 'g')], capture_output=True, text=True, env={**os.environ, **env})
        if r.returncode: o.append((False, name + 'the translator ended: ' + r.stderr[-200:])); continue
        if pic is None: (t / 'where.h').write_text(f'constexpr tmx::u32 kFlag = 0x{at["flag"]:X};\n'); (t / 'h.cpp').write_text(WAIT); jobs.append((t, name)); continue
        s = ''.join(x.read_text('utf8') for x in (t / 'g').glob('p00_[0-9]*.cpp')); fn = {x[:5]: x for x in s.split('SPU_FN(p00_')}; f, main = fn.get(f'{at["f"]:05X}', ''), fn.get(f'{AT + 0x40:05X}', '')
        o.append((all(re.search(rf'if \(to{" - B" if pic else ""} == 0x{at[f"c{k}"]:X}\)', f) for k in range(CASES)) and 'goto J;' not in f, name + 'the jump goes straight to its cases'))
        behind = main.split('if ((n = spu_call(', 1)[-1].split('\n')[0]; again = {int(x) for x in re.findall(r'r(\d+) = c\.r\[', behind)}; o.append((again == {4, 5, 6}, name + f'behind the call the caller fetches only what the function may have changed ({len(again)} registers)'))
        (t / 'where.h').write_text(f'constexpr bool kPic = {str(pic).lower()}; constexpr tmx::u32 kCases = {CASES}, kTable = 0x{at["table"]:X}, kBack = 0x{at["back"]:X}, kFirst = 0x{at["c0"]:X};\n'); (t / 'h.cpp').write_text(HARNESS); jobs.append((t, name))
    for t, name in jobs:
        r = subprocess.run([str(where.CLANG_CL), '-nologo', '-std:c++20', '-O1', '-EHsc', '-arch:AVX2', '-clang:-ffp-contract=off', '-clang:-frounding-math', '-w', '-D_CRT_SECURE_NO_WARNINGS', '-DTMX_SPU_ONLY_NARROW', f'-I{K / "runtime/include"}', 'h.cpp', str(K / 'runtime/src/spu_run.cpp'), *(f'g/{p.name}' for p in (t / 'g').glob('*.cpp')), '-Feh.exe'], cwd=t, capture_output=True, text=True)
        if r.returncode: o.append((False, name + 'it does not compile: ' + (r.stdout + r.stderr)[-600:])); continue
        try: r = subprocess.run([str(t / 'h.exe')], cwd=t, capture_output=True, text=True, timeout=60); o.append((r.returncode == 0, name + (r.stdout.strip().replace('\n', '; ') or f'ended with {r.returncode:X}')))
        except subprocess.TimeoutExpired: o.append((False, name + 'no end'))
    return o
if __name__ == '__main__':
    T = K / 'tools/spu/translate.py'; bad = 0
    with tempfile.TemporaryDirectory() as t:
        for ok, what in check(Path(t), T): bad += not ok; print('ok  ' if ok else 'BAD ', what)
        if '--mutate' in sys.argv:
            def one(n):
                what, old, new = MUTANTS[n]; s = T.read_text('utf8'); d = Path(t) / f'm{n}/spu'; d.mkdir(parents=True); [(d / x.name).write_bytes(x.read_bytes()) for x in T.parent.glob('*.py')]
                if s.count(old) != 1: return what, None
                (d / 'translate.py').write_text(s.replace(old, new), 'utf8'); return what, [w for ok, w in check(d.parent / 't', d / 'translate.py') if not ok]
            with ThreadPoolExecutor(2) as ex:
                for what, seen in ex.map(one, range(len(MUTANTS))): bad += not seen; print('ok   noticed: ' if seen else 'BAD  NOT NOTICED: ' if seen is not None else 'BAD  its place is not there: ', what, '  <-', (seen or [''])[0][:150])
    print('all right' if not bad else f'{bad} bad'); sys.exit(bad != 0)
