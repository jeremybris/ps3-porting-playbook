"""Does ppu.exe --scratch --poison notice mistakes in the look at the whole program (tools/ppu/scratch.cpp)? python ../kit/tests/ppu/programs/mutate.py [NUMBER ...]        in the folder of the game, after run.sh has passed once
Each mutant is one mistake, planted in a copy of the translator. Says who noticed it: the program with nonsense in the registers that count as dead (poison), and the one without (scratch), where a mistake can stay hidden because the old value is still there.
Ends with 1 if one got past the nonsense."""
import os, shutil, subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'tools')); import where; K = where.enter(); T = Path('build/tests/programs')
WORDS = Path(__file__).resolve().parents[1] / 'scratch_test.py'           # mistakes that only this test can notice: what it does is in the text above it. All others: run.sh
MUTANTS = [
    ('a carry is not read by the next addition', "e.use |= use & ~e.def;", "use &= ~CA; e.use |= use & ~e.def;"),
    ('a loop on the counter does not read it', 'use |= t.bit, def |= t.bit;', 'def |= t.bit;'),
    ('a conditional jump that is not taken leads nowhere', 'if (!jump_always(w)) go |= next;', ''),
    ('a function that ends with a jump hands nothing back for its caller', 'if (all) grow(f[q->second].ret, y.ret); ', ''),
    ('a jump to another function: what that one reads is forgotten', 'r |= f[q->second].li; } return r;', '} return r;'),
    ('a call: what the function reads is forgotten', 'li = f[q->second].li; } }', '} }'),
    ('a call: what is read behind it is not asked for', 'if (all) grow(f[q->second].ret, next); li', 'li'),
    ('behind a pointer nobody reads r12', "grow(any_li, f[i].li);", "grow(any_li, f[i].li & ~(u32)R12);", ('any_ret |= next;', 'any_ret |= next & ~(u32)R12;')),
    ('behind a pointer nobody reads anything', "grow(any_li, f[i].li);", ";"),
    ('a copy of the whole condition register is always only saved', 'return seen && !all ? bits : (u32)ALL;', 'return 0;'),
    ('the fields 5, 6 and 7 are not read', 'u32 cr_bit(u32 n) {', 'u32 cr_bit(u32 n); u32 cr_read(u32 n) { return n < 8 ? cr_bit(n) : 0; }\nu32 cr_bit(u32 n) {', ('= cr_bit(number(s, i + 5)); (assigned(s, s.find(\']\', i) + 1) ? def : use) |= bit;', '= cr_bit(number(s, i + 5)); (assigned(s, s.find(\']\', i) + 1) ? def : use) |= assigned(s, s.find(\']\', i) + 1) ? bit : cr_read(number(s, i + 5));')),
    (WORDS, 'the number of a system call is not read', "if (s.find(\"system_call(\") != S::npos) use |= R11;", ''),
    (WORDS, 'what the runtime puts in the place of a function never comes back either', 'back[i] = p.hooks.count(p.functions[i].start) != 0;', ''),
    (WORDS, 'a trap that a patch takes out still ends the program', ' && !p.patches.count(a); }', '; }'),
    (WORDS, 'a call that a patch may leave out never comes back', ' || p.patches.count(a)) return false; auto q', ') return false; auto q'),
    (WORDS, 'the program goes on behind a trap', 'lost(a, w) || stops(p, a, w) ?', 'lost(a, w) ?'),
    (WORDS, 'a copy of the whole condition register is followed straight on only', 'if (o != 19) go(jump_target(a, w)); else if (auto q = p.tables.find(a); q != p.tables.end()) { for', 'if (o != 19) ; else if (auto q = p.tables.find(a); q != p.tables.end()) { for'),
    (WORDS, 'a function that ends with a call never comes back, even if what follows is a piece of it', ' && (q == of.end() || called[q->second])', ''),
    (WORDS, 'the overflow bit stays what it was before a call', 'S(so_set ? "l.so = c.so; " : "") + ', ''),
    ('a comparison writes the wrong field', 'def |= field_bits(number(s, i + 9));', 'def |= ALL & 0xFFFFF;'),
]
def one(n):
    d = T / f'mutant{n}'; shutil.rmtree(d, ignore_errors=True); d.mkdir(parents=True); words, (what, *changes) = MUTANTS[n][0] is WORDS, [x for x in MUTANTS[n] if x is not WORDS]; changes = [changes[:2], *changes[2:]]
    for f in ('main.cpp', 'analyze.cpp', 'emit.cpp', 'scratch.cpp', 'ppu.h'): shutil.copy(K / 'tools/ppu' / f, d / f)
    s = (d / 'scratch.cpp').read_text('utf8')
    for old, new in changes:
        if s.count(old) != 1: return n, f'"{old}" stands there {s.count(old)} times', ''
        s = s.replace(old, new)
    (d / 'scratch.cpp').write_text(s, 'utf8'); r = subprocess.run([str(where.CLANG_CL), '-nologo', '-std:c++20', '-O1', '-EHsc', '-w', '-D_CRT_SECURE_NO_WARNINGS', *(str(d / f) for f in ('main.cpp', 'analyze.cpp', 'emit.cpp', 'scratch.cpp')), f'-Fe{d / "ppu.exe"}', f'-Fo{d}/'], capture_output=True, text=True)
    if r.returncode: return n, 'does not compile: ' + (r.stdout + r.stderr)[:600], ''
    if words: r = subprocess.run([sys.executable, '-B', WORDS, d / 'ppu.exe'], capture_output=True, text=True); shutil.rmtree(d, ignore_errors=True); return n, 'noticed' if 'BAD' in r.stdout else 'NOT noticed', 'scratch_test.py'
    said = []
    for w in ('poison', 'scratch'):
        r = subprocess.run([BASH, Path(__file__).with_name('run.sh').resolve().as_posix(), w], capture_output=True, text=True, env={**os.environ, 'PPU': './' + (d / 'ppu.exe').as_posix(), 'SAME': '1', 'OUT': f'_m{n}'}); o = r.stdout + r.stderr
        whole = sum(f'-- PowerPC compiled with O{k}' in o for k in (1, 2, 3)) == 3 and 'does not compile' not in o and '.cpp(' not in o; bad = ('FAILED' in o or 'bad call' in o or 'no function here' in o or r.returncode); said.append(f'the test did not run: {o[-400:]}' if not whole else 'noticed' if bad else 'NOT noticed')
    for p in (*T.glob(f'*_m{n}'), d): shutil.rmtree(p, ignore_errors=True)
    for p in T.glob(f'*_m{n}.*'): p.unlink()
    return n, *said
if __name__ == '__main__':
    BASH = shutil.which('bash', path=os.pathsep.join(p for p in os.environ['PATH'].split(os.pathsep) if 'system32' not in p.lower() and 'windowsapps' not in p.lower())) or 'bash'; missed = 0      # not WSL's
    for n, a, b in map(one, [int(x) for x in sys.argv[1:]] or range(len(MUTANTS))): print(f'{n:2} poison: {a}, without it: {b or "-"}   {next(x for x in MUTANTS[n] if x is not WORDS)}', flush=True); missed += a != 'noticed'
    print(f'{missed} got past the nonsense' if missed else 'all noticed'); sys.exit(missed != 0)
