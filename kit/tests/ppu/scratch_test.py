"""Registers that nobody reads any more (ppu.exe --scratch, tools/ppu/scratch.cpp): python ../kit/tests/ppu/scratch_test.py [PPU.exe]        in the folder of the game; needs no program of a game
What the C programs of tests/ppu/programs cannot hold: traps, functions that never come back, what hooks.txt and patches.txt change about both, system calls and imports. Functions of our own, put together word by word,
are translated with --scratch --poison (everything that counts as dead is filled with nonsense) and run. programs/mutate.py plants mistakes for this test, too."""
import re, struct, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools')); import where
a = [Path(x).resolve() for x in sys.argv[1:]]; K = where.enter().resolve(); EXE = a[0] if a else Path('build/tools/ppu.exe').resolve(); bad = 0; TEXT = 0x10000
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
src = (K / 'tests/ppu/row_test.py').read_text('utf8'); exec(src[src.index('D = lambda'):src.index('def const(')] + src[src.index('def elf('):src.index('def translate(')])      # the same small assembler and the same file around the words
bl = lambda words: 18 << 26 | (words * 4) & 0x3FFFFFC | 1; mfcr = lambda d: 31 << 26 | d << 21 | 19 << 1; TRAP = 0x7FE00008; SC = 0x44000002; STAY = 0x48000000
LENGTHS = [1, 2, 8, 2, 1, 4, 4, 4, 3, 1, 3, 10, 3, 5]; starts = [sum(LENGTHS[:k]) + 2 * k for k in range(len(LENGTHS) + 1)]; to = lambda me, word, other: bl(starts[other] - starts[me] - word)      # two words of filling behind each; the last one is the import's stub
FUNCTIONS = [lambda at: [BLR],
             lambda at: [li(11, 7), BLR],                                         # 1: says that something is wrong, and comes back
             lambda at: [D(11, 24, 3, 0), cmpwi(3, 5), bc(4, 2, 12), to(2, 3, 1), TRAP, bc(12, 26, 8), li(3, 9), BLR],      # 2: 0 stays 0, anything else becomes 9. What stands behind the trap asks a comparison from above, not one that 1 could have left
             lambda at: [li(11, 7), BLR],                                         # 3: gives r11 back
             lambda at: [STAY],                                                   # 4: never comes back
             lambda at: [to(5, 0, 3), to(5, 1, 4), add(3, 11, 11), BLR],          # 5: reads behind 4 what 3 gave. Only if 4 is replaced by something that comes back, or not called
             lambda at: [to(6, 0, 1), SC, addi(3, 3, 7), BLR],                    # 6: the number of a system call comes from 1, and only the runtime reads it
             lambda at: [li(11, 0x1234), to(7, 1, 14), addi(3, 3, 1), BLR],       # 7: an import: what is in r11 is nobody's business
             lambda at: [to(8, 0, 1), addi(11, 11, 1), BLR],                      # 8: 9 jumps behind its call, so that the translator cuts it there: it ends with a call, and comes back all the same
             lambda at: [STAY | (starts[8] + 1 - starts[9]) * 4 & 0x3FFFFFC],     # 9
             lambda at: [to(10, 0, 8), add(3, 11, 11), BLR],                      # 10: reads what 8 gives
             lambda at: [cmpwi(3, 5), to(11, 1, 1), mfcr(4), rlwinm(5, 4, 0, 8, 8), D(11, 8, 3, 0), bc(4, 10, 12), li(3, 1), BLR, rlwinm(3, 4, 3, 31, 31), BLR],      # 11: was it 5? Out of a copy of the whole condition register, and only behind a jump
             lambda at: [addis(4, 0, 0x8000), 31 << 26 | 4 << 21 | 1 << 16 | 467 << 1, BLR],      # 12: sets the overflow bit (mtxer)
             lambda at: [to(13, 0, 12), cmpwi(3, 5), mfcr(3), rlwinm(3, 3, 4, 31, 31), BLR]]      # 13: and a comparison behind the call copies it
MAIN = r"""
static TM_FUNC(back) { (void)c; (void)m; }
int main(int, char** a) {
    static Fn* table[0x4000]; for (auto& f : table) f = missing; g_code = table; g_code_begin = 0x10000; g_code_words = 0x4000; for (u32 i = 0; i < kCodeCount; i++) table[(kCode[i].at - 0x10000) / 4] = kCode[i].f; static u8 m[0x4000]; static Ppu c; int wrong = 0;
    auto run = [&](int k, u64 r3, u64 want) { memset(&c, 0, sizeof c); c.r[1] = 0x3000; c.r[3] = r3; table[((u32)strtoul(a[1 + k], nullptr, 16) - 0x10000) / 4](c, m); if (c.r[3] != want) { wrong++; printf("%d gives %llX, not %llX\n", k, c.r[3], want); } };
    for (int i = 0; i < 20; i++) { run(2, 0, 0); run(2, 3, 9); run(6, 0, 107); run(7, 0, 51); run(10, 0, 16); run(11, 5, 1); run(11, 4, 0); run(13, 0, 1); } if (a[16]) { table[((u32)strtoul(a[5], nullptr, 16) - 0x10000) / 4] = back; for (int i = 0; i < 20; i++) run(5, 0, 14); }
    printf("%d wrong\n", wrong); return wrong != 0;
}
"""
MAIN = src[src.index('HARNESS = r"""') + 14:src.index('int main(int, char** a) {')].replace('void import_call(Ppu&, u8*, u32) { exit(3); } void system_call(Ppu&, u8*) { exit(3); }', 'void import_call(Ppu& c, u8*, u32) { c.r[3] = c.r[11] != 0x1234 ? 50 : 60; } void system_call(Ppu& c, u8*) { c.r[3] = c.r[11] == 7 ? 100 : 200; }') + MAIN
flags = re.search(r"^flags = '([^']*)'", (K / 'tools/build_game.py').read_text('utf8'), re.M)[1].split()
with tempfile.TemporaryDirectory() as T:
    T = Path(T); d, at = elf(FUNCTIONS, True); assert at == [TEXT + 4 * s for s in starts]; (T / 'x.elf').write_bytes(d); (T / 'x.txt').write_text('\n'.join(f'{x:X}' for x in at)); (T / 'h.cpp').write_text(MAIN)
    def translate(*more):
        r = subprocess.run([str(EXE), '--elf', 'x.elf', 'x.txt', 'o', '--jobs', '1', *more], cwd=T, capture_output=True, text=True); t = ''.join(p.read_text() for p in (T / 'o').glob('ppu_0*.cpp')) if not r.returncode else ''; return r.stdout + r.stderr, lambda k: t[t.index(f'TM_FUNC(f_{at[k]:08X})'):].split('\n}')[0] if t else ''
    def run(*more):
        r = subprocess.run([str(where.CLANG_CL), *flags, '-EHsc', '-w', '-D_CRT_SECURE_NO_WARNINGS', f'-I{K / "runtime/include"}', 'h.cpp', *(f'o/{p.name}' for p in (T / 'o').glob('*.cpp')), '-Feh.exe'], cwd=T, capture_output=True, text=True)
        if r.returncode: return 'does not compile: ' + (r.stdout + r.stderr)[-900:]
        r = subprocess.run([str(T / 'h.exe'), *(f'{x:X}' for x in at), *more], capture_output=True, text=True); return r.stdout.strip().replace('\n', ', ') or f'ended with {r.returncode}'
    s, body = translate(); say('Local' not in ''.join(map(body, range(14))) and 'scratch' not in s, 'without the option no register stays out of memory'); s, body = translate('--poison'); say('--poison is a test of --scratch' in s, 'nonsense without --scratch is refused')
    s, body = translate('--scratch'); say(all('tmx::Local l{}' in body(k) and 'poison' not in body(k) for k in range(14) if k != 12), 'with it every function keeps them, except the one that sets the overflow bit, and there is no nonsense')
    given = lambda k, x: f'c.{x} = l.' in body(k); say(not given(1, 'cr[26]'), 'nothing is asked of a function behind whose call a trap stands')
    s, body = translate('--scratch', '--poison'); x = run(); say(x == '0 wrong', 'and the functions are right, with nonsense in what nobody reads: ' + x)
    (T / 'hooks.txt').write_text(f'{at[4]:X}\n'); s, body = translate('--scratch', '--poison', '--hooks', 'hooks.txt'); x = run('replaced'); say(x == '0 wrong', 'a function that never comes back is replaced by one that does: ' + x)
    (T / 'p.txt').write_text(f'{at[2] + 16:X} {TRAP:X} 60000000 X\n'); s, body = translate('--scratch', '--patches', 'p.txt'); say(given(1, 'cr[26]'), 'a trap that a patch takes out: what stands behind it is asked for')
    (T / 'p.txt').write_text(f'{at[5] + 4:X} {FUNCTIONS[5](0)[1]:X} tick X\n'); s, body = translate('--scratch', '--patches', 'p.txt'); say(given(3, 'r[11]'), 'a call that never comes back, and that a patch may leave out: what stands behind it is asked for')
print('all right' if not bad else f'{bad} bad'); sys.exit(bad != 0)
