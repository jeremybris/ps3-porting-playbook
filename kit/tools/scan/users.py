"""Which code uses an address (a text, a variable, a table), also when it is reached through a second table of addresses.
   python -I kit/tools/scan/users.py EBOOT.elf ADDR[-END] | "TEXT" ...        TEXT: every place where it stands in the data
   python -I kit/tools/scan/users.py --self-test
The compiler keeps addresses in the TOC, and code loads them from there: lwz r9, x(r2). A large program has more than fit into the 64 KB of one TOC. Some then have several TOCs; others keep one TOC and pools behind it: lwz r30, x(r2) gives a pool, and lwz r9, y(r30)
the address. Whoever only searches the loads from r2 finds nobody and takes the text for unused. So the registers are followed here: TOC, pool, mr, addi, up to the end of the function; those that a call may change are forgotten at each bl.
The registers that a function gives back at its end (ld r30, x(r1)) stay known: compilers put the rare parts of a function behind its end, and those go on with them.
What it cannot see: an address that is worked out (lis/addi of a base with an index), handed over as an argument, or read from an object. "nobody" is therefore no proof."""
import bisect, collections, re, struct, sys, tempfile
from pathlib import Path
import numpy as np
class Program:
    def __init__(s, path):
        d = s.d = Path(path).read_bytes(); ph, n = struct.unpack_from('>Q', d, 32)[0], struct.unpack_from('>H', d, 56)[0]; P = [struct.unpack_from('>IIQQQQQQ', d, ph + 56 * i) for i in range(n)]
        P = [p for p in P if p[0] == 1 and p[5]]; s.code = next(p for p in P if p[1] & 1); s.data = [p for p in P if p is not s.code]; lo, hi = s.code[3], s.code[3] + s.code[5]; s.words = {}
        pairs = []
        for p in P: s.words[p[3]] = np.frombuffer(d, '>u4', p[5] // 4, p[2]).astype(np.int64)
        ends = [(p[3], p[3] + p[6]) for p in s.data]
        for p in s.data:                                              # descriptors: the address of a function, and its TOC
            w = s.words[p[3]]; k = np.nonzero((w[:-1] >= lo) & (w[:-1] < hi) & (w[:-1] & 3 == 0))[0]; k = k[[any(a <= int(t) - 0x8000 < e or a <= int(t) < e for a, e in ends) for t in w[k + 1]]] if len(k) else k; pairs += zip(w[k].tolist(), w[k + 1].tolist())
        many = collections.Counter(t for _, t in pairs); top = max(many.values(), default=0); s.tocs = {t for t, c in many.items() if c * 50 > top}; pairs = sorted(p for p in pairs if p[1] in s.tocs); s.at = [a for a, _ in pairs]; s.toc = [t for _, t in pairs]
        if not pairs: sys.exit('no function descriptors found: is this the unpacked program?')
    def word(s, a):
        for v, w in s.words.items():
            if v <= a < v + 4 * len(w) and a & 3 == 0: return int(w[(a - v) // 4])
    def places(s, text): return [p[3] + m.start() for p in s.data + [s.code] for m in re.finditer(re.escape(text.encode()), s.d[p[2]:p[2] + p[5]])]
    def loads(s):                                                     # (where, start of the function, address that is in the register now, how it came there)
        base = s.code[3]; w = s.words[base]; op, rt, ra = w >> 26, w >> 21 & 31, w >> 16 & 31; start = (w & 0xFFFF8003) == 0xF8218001; known = np.zeros(len(w), bool); known[[(a - base) // 4 for a in s.at]] = True
        x = w >> 1 & 1023; keep = start | known | (w == 0x4E800020) | ((op == 18) & (w & 1 == 1)) | (((op == 14) | (op == 32)) & (ra != 1)) | (((op == 15) | (op >= 33) & (op <= 35) | (op == 58) & ((ra != 1) | (rt < 14)) | (op == 40)) & (rt > 2)) | ((op == 31) & (x == 444))
        held, begin = {}, base; toc = s.toc[0]; L = w.tolist(); known = known.tolist(); start = start.tolist()
        for k in np.nonzero(keep)[0].tolist():
            i, a = L[k], base + 4 * k; o, t, r = i >> 26, i >> 21 & 31, i >> 16 & 31
            if known[k] or start[k]:
                if known[k]: toc = s.toc[bisect.bisect_right(s.at, a) - 1]
                held, begin = {2: (toc, '')}, a
                if start[k]: continue
            v = i & 0xFFFF; v -= (v & 0x8000) << 1
            if o == 32:
                h = held.get(r); held.pop(t, None) if t != 2 else None
                if h and t != 2:
                    c = h[0] + v; yield a, begin, c, h[1] + f' [{c:X}]'      # the variable itself is read
                    x = s.word(c) if r == 2 or h[1].count('>') < 2 and any(p[3] <= c < p[3] + p[5] for p in s.data) else None
                    if x and any(p[3] <= x < p[3] + p[6] for p in s.data + [s.code]): held[t] = (x, h[1] + f'{c:X} > '); yield a, begin, x, held[t][1]
            elif o == 14:
                h = held.get(r); held.pop(t, None) if t != 2 else None
                if h and t != 2: held[t] = (h[0] + v, h[1]); yield a, begin, h[0] + v, h[1]
            elif o == 31:                                             # or: mr when both sources are the same
                h = held.get(t) if t == (i >> 11 & 31) else None
                if r != 2: held.pop(r, None); held.update({r: h} if h else {})
            elif o == 18:
                for n in (0, *range(3, 13)): held.pop(n, None)
            elif i != 0x4E800020: held.pop(t, None)
def show(path, asked):
    p = Program(path); W = []
    for q in asked:
        m = re.fullmatch(r'(?:0x)?([0-9A-Fa-f]{5,8})(?:-(?:0x)?([0-9A-Fa-f]{5,8}))?', q); W += [(q, int(m[1], 16), int(m[2] or m[1], 16))] if m else [(f'"{q}" at {a:X}', a, a) for a in p.places(q)] or [(f'"{q}" stands nowhere', 1, 0)]
    found = collections.defaultdict(dict)
    for a, f, v, how in p.loads():
        for i, (_, lo, hi) in enumerate(W):
            if lo <= v <= hi: found[i].setdefault(a, (f, v, how))
    for i, (name, lo, hi) in enumerate(W):
        print(name + ':' + ('' if found[i] or lo > hi else ' nobody found (no proof, see --help)'))
        for a, (f, v, how) in found[i].items(): print(f'  {a:X} in {f:X}' + (f': {v:X}' if lo != hi else '') + f'   by {how.strip(" >") or "TOC"}')
    return found
def self_test():
    A, D = 0x10000, 0x40000; toc = D + 0x8000; pool = D + 0x4000; other = D + 0x5000; text = D + 0x6000; var = D + 0x6100; put = lambda b, a, v: struct.pack_into('>I', b, a - D, v); data = bytearray(0x9000)
    put(data, toc - 0x7F00, pool); put(data, toc - 0x7EFC, var); put(data, pool + 8, text); put(data, toc - 0x7EF8, other); put(data, other + 8, var); data[text - D:text - D + 7] = b'OPTIONS'
    lwz = lambda t, v, a: 32 << 26 | t << 21 | a << 16 | v & 0xFFFF; mr = lambda a, s: 31 << 26 | s << 21 | a << 16 | s << 11 | 444 << 1; enter, call, ret = 0xF821FF91, 0x48000001, 0x4E800020
    F = [[enter, lwz(30, -0x7F00, 2), mr(29, 30), call, lwz(9, 8, 29), ret], [enter, lwz(9, -0x7EFC, 2), lwz(3, 0, 9), ret], [enter, lwz(9, -0x7F00, 2), call, lwz(10, 8, 9), ret], [enter, lwz(30, -0x7EF8, 2), lwz(9, 8, 30), 58 << 26 | 30 << 21 | 1 << 16 | 0x60, ret, lwz(11, 8, 30), 18 << 26 | 0x3FFFFEC]]; code, starts = [], []
    for f in F: starts.append(A + 4 * len(code)); code += f
    for i, a in enumerate(starts): put(data, D + 0x7000 + 8 * i, a); put(data, D + 0x7004 + 8 * i, toc)
    c = struct.pack(f'>{len(code)}I', *code); h = bytearray(0x100); h[:4] = b'\x7fELF'; struct.pack_into('>Q', h, 32, 64); struct.pack_into('>H', h, 56, 2); struct.pack_into('>IIQQQQQQ', h, 64, 1, 5, 0x100, A, A, len(c), len(c), 16); struct.pack_into('>IIQQQQQQ', h, 120, 1, 6, 0x100 + len(c), D, D, len(data), len(data), 16)
    with tempfile.TemporaryDirectory() as t: p = Path(t) / 'x.elf'; p.write_bytes(bytes(h) + c + data); r = show(p, ['OPTIONS', f'{var:X}', '49999'])
    ok = {'the text, over a pool, mr and a call': list(r[0]) == [starts[0] + 16], 'the variable: over the TOC, read, and over a pool': sorted(r[1])[:3] == [starts[1] + 4, starts[1] + 8, starts[3] + 8], 'a part that lies behind the end of its function': starts[3] + 20 in r[1], 'a register that the call may change is forgotten': starts[2] + 12 not in r[0], 'nobody': not r[2]}
    for k, v in ok.items(): print('ok  ' if v else 'BAD ', k)
    return not all(ok.values())
if __name__ == '__main__':
    a = sys.argv[1:]; sys.stdout.reconfigure(encoding='utf-8')
    if '--self-test' in a: sys.exit(self_test())
    if len(a) < 2: print(__doc__); sys.exit(2)
    show(a[0], a[1:])
