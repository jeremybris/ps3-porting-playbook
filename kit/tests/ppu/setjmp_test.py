"""Stubs of the linker that lead to setjmp (tools/ppu/analyze.cpp): python ../kit/tests/ppu/setjmp_test.py [PPU.exe]        in the folder of the game; needs no program of a game
A made-up program calls setjmp directly, over a stub that ends with a jump, and over one that names the whole address and jumps over the counter. Who calls any of them has to keep a place for longjmp to come back to; a stub to
another function must not, and a jump to setjmp that is none of these has to be said."""
import re, struct, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools')); import where
a = [Path(x).resolve() for x in sys.argv[1:]]; K = where.enter().resolve(); EXE = a[0] if a else Path('build/tools/ppu.exe').resolve(); bad = 0; TEXT = 0x10000
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
STD2, BCTR, BLR, NOP = 0xF8410028, 0x4E800420, 0x4E800020, 0x60000000
SET, LONG = [0x3863000F, 0x786306E4, 0xF8230000, 0xF8430008, 0x38600000, BLR], [0x3863000F, 0x786306E4, 0xE8230000, 0xE8430008, 0x38600001, BLR]
def full(to, high=1, low=1, first=STD2): return ([first] if first else []) + [0x3C420001] * high + [0x3842FFFC] * low + [0x3D600000 | (to + 0x8000 >> 16) & 0xFFFF, 0x396B0000 | to & 0xFFFF, 0x7D6903A6, BCTR]
def short(at, to): return [STD2, 0x3C420001, 0x3842FFFC, 0x48000000 | (to - at - 12) & 0x3FFFFFC]
def translate(stub, pad=0):                                            # setjmp, longjmp, another function, the stub, who calls the stub. pad: words in front, so that the low half of setjmp's address is above 7FFF
    words = [NOP] * pad; at = {}
    def put(name, w): at[name] = TEXT + 4 * len(words); words.extend(w + [NOP] * 2)
    put('set', SET); put('long', LONG); put('other', [0x38600007, BLR]); put('stub', stub(TEXT + 4 * len(words), at)); here = TEXT + 4 * len(words)
    put('caller', [0x7C0802A6, 0xF8010010, 0xF821FF91, 0x48000001 | (at['stub'] - here - 12) & 0x3FFFFFC, NOP, 0x38210070, 0xE8010010, 0x7C0803A6, BLR])
    code = struct.pack(f'>{len(words)}I', *words); size = len(code); shoff = 0x200 + size + 7 & ~7
    h = b'\x7fELF\2\2\1' + bytes(9) + struct.pack('>HHIQQQIHHHHHH', 2, 21, 1, TEXT, 64, shoff, 0, 64, 56, 1, 64, 2, 0) + struct.pack('>IIQQQQQQ', 1, 5, 0x200, TEXT, TEXT, size, size, 0x10000)
    f = bytearray(h); f += bytes(0x200 - len(f)) + code; f += bytes(shoff - len(f)) + bytes(64) + struct.pack('>IIQQQQIIQQ', 0, 1, 6, TEXT, 0x200, size, 0, 0, 4, 0)
    with tempfile.TemporaryDirectory() as T:
        p = Path(T); (p / 'x.elf').write_bytes(f); (p / 'x.txt').write_text('\n'.join(f'{x:X}' for x in at.values())); r = subprocess.run([str(EXE), '--elf', 'x.elf', 'x.txt', 'o', '--jobs', '1'], cwd=p, capture_output=True, text=True); s = r.stdout + r.stderr
        text = ''.join(x.read_text() for x in (p / 'o').glob('*.cpp')) if r.returncode == 0 else ''
    n = re.search(r'(\d+) stubs to setjmp', s); body = re.search(rf'TM_FUNC\(f_{at["caller"]:08X}\) \{{(.*?)\n\}}', text, re.S); return r.returncode, int(n.group(1)) if n else -1, 'NOT UNDERSTOOD' in s, 'TMX_SETJMP' in body.group(1) if body else None, s
for what, stub, pad, want in (('a stub with a jump', lambda here, at: short(here, at['set']), 0, (1, False, True)), ('a stub with the whole address', lambda here, at: full(at['set']), 0, (1, False, True)),
                              ('the same, setjmp where the low half counts as negative', lambda here, at: full(at['set']), 0x2100, (1, False, True)), ('only the high addition', lambda here, at: full(at['set'], 1, 0), 0, (1, False, True)),
                              ('only the low addition', lambda here, at: full(at['set'], 0, 1), 0, (1, False, True)), ('no addition at all', lambda here, at: full(at['set'], 0, 0), 0, (1, False, True)), ('a stub to another function', lambda here, at: full(at['other']), 0, (0, False, False)),
                              ('a stub to longjmp', lambda here, at: full(at['long']), 0, (0, False, False)), ('nothing keeps r2: said, not guessed', lambda here, at: full(at['set'], first=NOP), 0, (0, True, False))):
    rc, n, lost, keeps, s = translate(stub, pad); say(rc == 0 and (n, lost, keeps) == want, what + ('' if rc == 0 and (n, lost, keeps) == want else f': {rc} {n, lost, keeps}, wanted {want}\n{s[-600:]}'))
print('all right' if not bad else f'{bad} WRONG'); sys.exit(bad != 0)
