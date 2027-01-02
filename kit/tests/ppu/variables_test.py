"""What one of Sony's libraries gives to another and takes from it without a call (tools/ppu/link_prx.py, NAME.variables): python tests/ppu/variables_test.py        no game: the library is made up"""
import struct, subprocess, sys, tempfile
from pathlib import Path
K = Path(__file__).resolve().parents[2]; BASE = 0x2000000; bad = 0
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
def library(path, gives, takes, kind=1):                                # one segment. gives: [(number, place)] behind one function; takes: [(number, [(place, what to add)])]. Every place counts from the library's beginning
    m = bytearray(0x600); relocs = []
    def words(at, *w): struct.pack_into(f'>{len(w)}I', m, at, *w)
    def place(at, to): words(at, 0); relocs.append((at, to))
    m[0x200:0x205] = b'libA\0'; m[0x210:0x215] = b'libB\0'; m[0x104:0x109] = b'made\0'; place(0x120, 0x500)      # the module's information, its table of contents
    for k, a in enumerate((0x140, 0x15C, 0x180, 0x1AC)): place(0x124 + 4 * k, a)
    struct.pack_into('>BBHHHH', m, 0x140, 0x1C, 0, 1, 1, 1, len(gives)); place(0x150, 0x200); place(0x154, 0x220); place(0x158, 0x260); words(0x220, 0x1234, *(n for n, _ in gives)); place(0x260, 0x2A0); place(0x2A0, 0x10); place(0x2A4, 0x500)
    for k, (_, a) in enumerate(gives): place(0x264 + 4 * k, a)
    struct.pack_into('>BBHHHHH', m, 0x180, 0x2C, 0, 1, 9, 0, len(takes), 0); place(0x190, 0x210); q = 0x400
    if takes: place(0x19C, 0x300); place(0x1A0, 0x340)
    for k, (n, where) in enumerate(takes):
        words(0x300 + 4 * k, n); place(0x340 + 4 * k, q)
        for a, add in where: words(q, kind, 0, add); place(q + 4, a); q += 12
        words(q, 0); q += 4
    rel = b''.join(struct.pack('>QHBBIQ', at, 0, 0, 0, 1, to) for at, to in relocs); seg = [(1, 5, 0x100, 0, 0x200, len(m), len(m), 16), (0x700000A4, 0, 0x100 + len(m), 0, 0, len(rel), 0, 8)]
    head = b'\x7fELF\2\2\1\x66' + bytes(8) + struct.pack('>HHIQQQIHHHHHH', 0xFFA4, 21, 1, 0, 64, 0, 0, 64, 56, 2, 0, 0, 0); path.write_bytes((head + b''.join(struct.pack('>IIQQQQQQ', *s) for s in seg)).ljust(0x100, b'\0') + m + rel)
with tempfile.TemporaryDirectory() as t:
    t = Path(t); out = t / 'out.elf'
    def link(**k): library(t / 'in.prx', **k); return subprocess.run([sys.executable, '-I', str(K / 'tools/ppu/link_prx.py'), str(t / 'in.prx'), f'{BASE:X}', str(out)], capture_output=True, text=True)
    r = link(gives=[(0xAABBCCDD, 0x510), (0x11, 0x520)], takes=[(0x99, [(0x530, 0), (0x534, 0x1C)]), (0x88, [(0x538, 4)])]); say(not r.returncode, 'linked ' + r.stderr[-300:])
    if r.returncode: sys.exit(1)
    say(out.with_suffix('.exports').read_text().split('\n')[0] == f'libA 00001234 {BASE + 0x2A0:X}', 'the function is an export as before, and no variable is among them'); say(len(out.with_suffix('.exports').read_text().split('\n')) == 2, '   it is the only one')
    have = out.with_suffix('.variables').read_text().split('\n') if out.with_suffix('.variables').exists() else []
    say(have == [f'gives libA AABBCCDD {BASE + 0x510:X}', f'gives libA 00000011 {BASE + 0x520:X}', f'takes libB 00000099 {BASE + 0x530:X} 0', f'takes libB 00000099 {BASE + 0x534:X} 1C', f'takes libB 00000088 {BASE + 0x538:X} 4', ''], 'what it gives and what it takes, with every place' + ('' if have else ': no list'))
    r = link(gives=[], takes=[]); say(not r.returncode and not out.with_suffix('.variables').exists(), 'a library without variables has no list, and an old one is taken away ' + r.stderr[-300:])
    r = link(gives=[], takes=[(0x99, [(0x530, 0)])], kind=6); say(r.returncode and 'kind 6' in r.stderr, 'a place of another kind stops the work, with its number')
sys.exit(bad != 0)
