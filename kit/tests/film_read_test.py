"""tools/film_read.py: a film that is made up here, with scripts by film_script.py and bytes by hand, is read back as what was put in. Needs no game: python tests/film_read_test.py. Written by an AI (Claude)."""
import struct, sys, zlib
from pathlib import Path
KIT = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(KIT / 'tools')); import film_read as r, film_script as f; failed = 0
def need(right, what):
    global failed; failed += not right; print('right' if right else 'WRONG', what)
def tag(kind, b): return struct.pack('<HI', kind << 6 | 63, len(b)) + b if len(b) >= 63 else struct.pack('<H', kind << 6 | len(b)) + b
def film(inner, first=b'GFX'):
    head = bytes([0x78, 0, 5, 0x5F, 0, 0, 0xF, 0xA0, 0]) + struct.pack('<HH', 30, 1); whole = first + b'\x08' + struct.pack('<I', 8 + len(head) + len(inner)); return whole + head + inner
def lines(code, name='x'): d = film(tag(12, code) + tag(1, b'') + tag(0, b'')); (_, a, e), = r.parts(d); return [x.split(' ', 1)[1].strip() for x in r.read(d, (a, e)) if x[:6].strip()]
code = f.compile_film("""
_root.a = [1, "two", None]
b.c(3 + 4 * x, True)
if x < 5:
    y = -2.5
else:
    y = z[1]
def go(p, q):
    t = p + q
    return this.m[t].n
""")
l = lines(code); text = '\n'.join(l)
need("_root.a = [1, 'two', undefined]" in text, 'a list, a text and nothing')
need('b.c((3 + (4 * x)), true)' in text, 'a call with a sum')
need('y = -2.5' in text and 'y = z[1]' in text and sum('goto' in x for x in l) == 2, 'if and else, with two jumps')
need(any(x.startswith('function go(p, q)') and 'var t = (p + q)' in x and 'return this.m[t].n' in x for x in l), 'a function, its names, its own variable')
hand = b'\x96\x02\0\x05\1' + b'\x9D\2\0\1\0' + b'\x3E' + b'\x99\2\0' + struct.pack('<h', -16) + b'\0'      # true; if: over one instruction; return; and back to the first one
d = film(tag(12, hand) + tag(0, b'')); (_, a, e), = r.parts(d); jumps = [int(x.split('goto ')[1], 16) - a for x in r.read(d, (a, e)) if 'goto' in x]; need(jumps == [11, 0], 'a jump forward and one back lead to the right places')
# by hand: words from a pool, a function with registers (this in 1, the argument in 2), a value put into a register; then one with this in 1, _root in 2 and the argument in 3
pool = b'\x88' + struct.pack('<HH', 2 + 9, 3) + b'ab\0cde\0m\0'[:9] ; inner = bytes([0x96, 2, 0, 4, 1]) + bytes([0x96, 2, 0, 8, 1]) + bytes([0x96, 2, 0, 4, 2]) + b'\x4F' + bytes([0x96, 5, 0, 7, 9, 0, 0, 0]) + bytes([0x87, 1, 0, 3, 0x17])
head2 = b'fn\0' + struct.pack('<HBH', 1, 4, 1) + b'\x02' + b'arg\0' + struct.pack('<H', len(inner)); two = b'\x8E' + struct.pack('<H', len(head2)) + head2 + inner
l = lines(pool + two + b'\0'); need(any('function fn(arg)' in x and 'this.cde = arg' in x and 'r3 := 9' in x for x in l), 'words from the pool, names of registers'); need(not any(x.rstrip().endswith(' r3') for y in l for x in y.split('\n')), 'a register that is thrown away makes no line')
body3 = bytes([0x96, 2, 0, 4, 1, 0x96, 2, 0, 8, 0, 0x96, 2, 0, 4, 2, 0x4F]); head3 = b'fn\0' + struct.pack('<HBH', 1, 5, 1 | 64) + b'\x03' + b'arg\0' + struct.pack('<H', len(body3))
l = lines(pool + b'\x8E' + struct.pack('<H', len(head3)) + head3 + body3 + b'\0'); need(any('this.ab = _root' in x for x in l), 'two registers that Flash fills itself')
l = lines(b'\x5F\0'); need('<0x5f>' in ' '.join(l), 'an unknown instruction is named and not left out')
named = film(tag(56, struct.pack('<HH', 1, 7) + b'__Packages.a.B\0') + tag(59, struct.pack('<H', 7) + code) + tag(0, b'')); need([n for n, *_ in r.parts(named)] == ['__Packages.a.B'], 'a class has its name')
plain = film(tag(12, code) + tag(0, b'')); packed = b'CFX' + plain[3:8] + zlib.compress(plain[8:]) + b'rubbish'; need(r.unpack(packed) == plain and r.unpack(plain + b'\0' * 9) == plain, 'a packed film, and one with rubbish behind it')
for bad, why in ((b'MZ' + plain[2:], 'no film'), (plain[:21] + b'\x3F\x03\xFF\xFF\0\0' + plain[27:], 'a tag that is too long')):
    try: list(r.tags(r.unpack(bad), 21)); need(False, why)
    except ValueError: need(True, why + ' is refused')
print(f'{failed} wrong'); sys.exit(bool(failed))
