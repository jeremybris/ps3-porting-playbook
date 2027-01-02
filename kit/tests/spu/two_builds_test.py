"""The SPU programs are compiled twice, for AVX-512 and for AVX2 (SPU_ISA in tmx/spu.h), and both go into one program: python tests/spu/two_builds_test.py [--mutate] [FOLDER]        no game; a compiler, a few seconds
Compiled with -Ob0: in a file as small as this one the compiler would build every function into its caller, and no name would be left to see.
A function that both bring under one name is kept once by the linker, from either of them. If that is the AVX-512 one, the other programs call it too, and a processor without AVX-512 stops with an illegal instruction.
Only what SOURCE uses is seen here; the objects of a real game are the full look.
So no function may have the same name in both, in the usual build and in the one that counts (TMX_SPU_COUNT). FOLDER: looks at the finished objects of a game as well (build/spu/obj: pNAME.obj beside pNAMEw.obj)."""
import struct, subprocess, sys, tempfile
from pathlib import Path
K = Path(__file__).resolve().parents[2]; sys.path[:0] = [str(K / 'tools')]; import where
WIDE = ['-clang:-march=x86-64-v4', '-clang:-mavx512vbmi', '-clang:-mprefer-vector-width=256']; SPU_H = K / 'runtime/include/tmx/spu.h'
SOURCE = '''#include "tmx/spu.h"
using namespace tmx;
static u32 part(Spu& c, u8* __restrict ls, u32 pc) { const SpuProgram& p = *(const SpuProgram*)c.r; V x = _mm_load_si128((V*)c.r), y = spu::fa(x, x);
    if (!spu_can_wide()) return pc; pc = spu_call_at(c, ls, p, 0, pc, pc + 4); spu_out(c, ls, 30, spu_in(c, ls, 29)); y = spu::frds(y, pc);
    SPU_SIZE("p", pc, 1, x) SPU_HIT("p", pc, 1, 0) SPU_LOOK("p", "f", 1, x, 64) SPU_SAME("p", "f", y) SPU_COUNT(p, pc) _mm_store_si128((V*)c.r, y); return pc; }
namespace tmx { namespace SPU_ISA_NAME { extern SpuFn* const made = part; } }
'''
MUTANTS = [('spu_size once for both', 'static inline void spu_size(', 'inline void spu_size('), ('spu_listed once for both', 'template <class T> static void spu_listed(', 'template <class T> void spu_listed('),
           ('in the usual build: spu_call once for both', 'TM_INLINE u32 spu_call(Spu', 'inline u32 spu_call(Spu'), ('in the usual build: spu_find once for both', 'TM_INLINE SpuFn* spu_find(', 'inline SpuFn* spu_find(')]
def functions(obj):                                                    # the functions of an object that the linker knows by name
    b = Path(obj).read_bytes(); big = b[:4] == b'\0\0\xff\xff'
    if big: n, at, count = *struct.unpack_from('<I', b, 44), *struct.unpack_from('<II', b, 48); head, size, fmt = 56, 20, '<IiHBB'
    else: n, at, count = struct.unpack_from('<H', b, 2)[0], *struct.unpack_from('<II', b, 8); head, size, fmt = 20, 18, '<IHHBB'
    code = {i + 1 for i in range(n) if struct.unpack_from('<I', b, head + 40 * i + 36)[0] & 0x20}; names = at + size * count; out = set(); i = 0
    while i < count:
        e = b[at + size * i:at + size * (i + 1)]; _, section, _, kind, more = struct.unpack_from(fmt, e, 8)
        if kind == 2 and section in code:
            first, where_ = struct.unpack('<II', e[:8]); out.add((e[:8].rstrip(b'\0') if first else b[names + where_:b.index(b'\0', names + where_)]).decode())
        i += 1 + more
    return out
def both(folder, header=None):                                         # -> what both builds bring, usual and counting
    d = Path(folder); (d / 'two.cpp').write_text(SOURCE); found = {}; inc = []
    if header: (d / 'tmx').mkdir(exist_ok=True); (d / 'tmx/spu.h').write_text(header, 'utf8', newline='\n'); inc = [f'-I{d}', f'-I{SPU_H.parent}']
    for name, more in (('usual', []), ('counting', ['-DTMX_SPU_COUNT'])):
        have = []
        for isa, flags in (('wide', WIDE), ('narrow', ['-arch:AVX2'])):
            o = d / f'{name}_{isa}.obj'; r = subprocess.run([where.CLANG_CL, '-nologo', '-std:c++20', '-O2', '-Ob0', '-w', '-clang:-ffp-contract=off', '-clang:-frounding-math', f'-DSPU_ISA_NAME=test_{isa}', *inc, f'-I{SPU_H.parents[1]}', *more, *flags, '-c', str(d / 'two.cpp'), f'-Fo{o}'], capture_output=True, text=True)
            if r.returncode: sys.exit(r.stdout + r.stderr)
            have.append(functions(o)); assert have[-1] or name == 'usual', 'no function is seen at all'
        found[name] = have[0] & have[1]
    return found
def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']; bad = 0
    with tempfile.TemporaryDirectory() as t:
        for name, x in both(t).items(): print(('ok    ' if not x else 'WRONG ') + f'{name}: {len(x)} functions are in both builds under one name', *sorted(x)); bad += bool(x)
        if '--mutate' in sys.argv:
            text = SPU_H.read_text('utf8')
            for what, old, new in MUTANTS:
                assert text.count(old) == 1, what; x = both(t, text.replace(old, new)); seen = any(x.values()); print(('ok    noticed: ' if seen else 'WRONG not noticed: ') + what); bad += not seen
    for folder in a:
        n = 0; x = set()
        wide = [functions(o) for o in Path(folder).glob('p*w.obj') if (o.parent / f'{o.stem[:-1]}.obj').exists()]; names = {o.stem for o in Path(folder).glob('p*w.obj')}; n = len(wide) if all(wide) else 0      # every program has functions of its own
        narrow = [functions(o) for o in Path(folder).glob('*.obj') if o.stem not in names]; x = set().union(*wide) & set().union(*narrow) if n else set()
        print(('ok    ' if n and not x else 'WRONG ') + f'{folder}: {n} objects in both builds, {len(x)} functions under one name', *sorted(x)[:10]); bad += not n or bool(x)
    print(bad, 'wrong'); return bad > 0
if __name__ == '__main__': sys.exit(main())
