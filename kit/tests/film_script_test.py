"""tools/film_script.py: what is written in Python's grammar does the same as bytecode of a Flash film. The bytecode runs here in a small reader of its own, made after Adobe's SWF file format specification (version 19).
Needs no game: python tests/film_script_test.py. Written by an AI (Claude)."""
import struct, subprocess, sys, tempfile
from pathlib import Path
KIT = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(KIT / 'tools')); import film_script as f; failed = 0
def need(right, what):
    global failed; failed += not right; print('right' if right else 'WRONG', what)
class Back(Exception): pass
class Machine:
    def __init__(s): s.root = {}; s.root['_root'] = s.root; s.said = []
    def run(s, c, at, end, own):
        k = []; pop = k.pop
        def find(n): return own[n] if own is not None and n in own else s.root.get(n)
        def call(fn, a): return fn(*a) if fn else None
        while at < end:
            o = c[at]; at += 1; b = b''
            if o >= 0x80: n = struct.unpack_from('<H', c, at)[0]; b = c[at + 2:at + 2 + n]; at += 2 + n
            if o == 0: break
            elif o == 0x96:
                i = 0
                while i < len(b):
                    t = b[i]; i += 1
                    if t == 0: j = b.index(0, i); k.append(b[i:j].decode()); i = j + 1
                    elif t == 3: k.append(None)
                    elif t == 5: k.append(bool(b[i])); i += 1
                    elif t == 6: k.append(struct.unpack('<d', b[i + 4:i + 8] + b[i:i + 4])[0]); i += 8
                    elif t == 7: k.append(struct.unpack_from('<i', b, i)[0]); i += 4
                    else: raise ValueError(t)
            elif o == 0x1C: k.append(find(pop()))
            elif o == 0x1D: v = pop(); s.root[pop()] = v
            elif o == 0x3C: v = pop(); own[pop()] = v
            elif o == 0x4E: n = pop(); a = pop(); k.append(a[n] if isinstance(a, list) else a.get(n))
            elif o == 0x4F: v = pop(); n = pop(); pop()[n] = v
            elif o == 0x42: k.append([pop() for _ in range(pop())])
            elif o == 0x3D: fn = find(pop()); k.append(call(fn, [pop() for _ in range(pop())]))
            elif o == 0x52: n = pop(); fn = pop()[n]; k.append(call(fn, [pop() for _ in range(pop())]))
            elif o in (0x47, 0x0B, 0x0C, 0x0D, 0x3F, 0x48, 0x49):
                y = pop(); x = pop()
                if o == 0x47 and (isinstance(x, str) or isinstance(y, str)): k.append(str(x) + str(y))
                else: k.append({0x47: lambda: x + y, 0x0B: lambda: x - y, 0x0C: lambda: x * y, 0x0D: lambda: x / y, 0x3F: lambda: x % y, 0x48: lambda: x < y, 0x49: lambda: x == y}[o]())
            elif o == 0x12: k.append(not pop())
            elif o == 0x4C: k.append(k[-1])
            elif o == 0x17: pop()
            elif o == 0x9D: at += struct.unpack('<h', b)[0] if pop() else 0
            elif o == 0x99: at += struct.unpack('<h', b)[0]
            elif o == 0x9A: v = pop(); s.said.append((pop(), v)); assert b == b'\0'
            elif o == 0x3E: raise Back(pop(), len(k))
            elif o == 0x9B:
                j = b.index(0); name = b[:j].decode(); n = struct.unpack_from('<H', b, j + 1)[0]; j += 3; names = []
                for _ in range(n): e = b.index(0, j); names.append(b[j:e].decode()); j = e + 1
                size = struct.unpack_from('<H', b, j)[0]; assert j + 2 == len(b); s.root[name] = s.function(c, at, at + size, names); at += size
            else: raise ValueError(hex(o))
        assert not k, f'{len(k)} left on the stack'
    def function(s, c, at, end, names):
        def go(*a):
            try: s.run(c, at, end, dict(zip(names, a)))
            except Back as r: assert not r.args[1], 'something left on the stack at a return'; return r.args[0]
        return go
def film(source): m = Machine(); c = f.compile_film(source); m.run(c, 0, len(c), None); return m
def value(e): return film(f'_root.x = {e}').root['x']
for e in ('1 + 2 * 3', '7 - 2 - 1', '(1 - 2) * -4', '9 % 4', '1 / 4', '-2.5', '3000000000', '1 < 2', '2 < 1', '2 <= 2', '3 <= 2', '2 >= 3', '3 >= 3', '3 > 2', '2 > 3', '1 != 2', '1 == 2', 'True and False', 'False or 5', '3 and 4', '0 or 0', 'not 1', '1 and 2 and 0', '0 or 0 or 7',
          '1 if 2 > 1 else 3', '1 if 2 < 1 else 3', '[1, 2, 3]', '[4, 5, 6][1]', '"a" + "b"', 'None', '1 < 2 and 3 < 4 or 5 < 4'): need(value(e) == eval(e), e)
need(value('"row" + 3') == 'row3', 'a number after a text')
m = film("""
def add(a, b):
    c = a * 10
    c += b
    return c
def count(n):
    i = 0
    while i < n:
        i = i + 1
        if i == 3:
            _root.three = True
        elif i == 4:
            _root.four = True
        else:
            _root.other = i
    return i
_root.o = _root
_root.a = add(1, 2)
_root.b = _root.o.add(3, 4)
_root.n = count(5)
_root.l = [0, 0]
_root.l[1] = 'x'
i = 8
geturl('FSCommand:A', 'step:' + 1)
"""); r = m.root
need(r['a'] == 12 and r['b'] == 34, 'arguments arrive in their order, in calls by name and through an object'); need(r['n'] == 5 and r['three'] and r['four'] and r['other'] == 5, 'while, if, elif, else')
need(r['l'] == [0, 'x'], 'a place in a list gets a value'); need(r['i'] == 8 and 'c' not in r, "a function's own names stay in it, the film's do not"); need(m.said == [('FSCommand:A', 'step:1')], 'geturl: address and text')
def refused(source):
    try: f.compile_film(source)
    except SystemExit as e: return str(e)
    return ''
need('line 2' in refused('a = 1\nfor x in y: pass'), 'what is not known is refused with its line'); need(refused('f(a=1)') != '' and refused('1 < 2 < 3') != '', 'named arguments and chains of comparisons are refused')
need('jump' in refused('if 1:\n' + '    _root.abcdefghijkl = "0123456789012345678901234567890123456789"\n' * 700), 'a jump that is too far is refused')
with tempfile.TemporaryDirectory() as t:
    t = Path(t); (t / 'c.py').write_text('_root.c = 1\n'); (t / 'one.py').write_text('_root.d = _root.c + 1\n'); r = subprocess.run([sys.executable, str(KIT / 'tools/film_script.py'), str(t / 'o.h'), str(t / 'one.py'), '--before', str(t / 'c.py')], capture_output=True, text=True)
    h = (t / 'o.h').read_text(); code = bytes(int(x) for x in h[h.index('{\n    ') + 2:h.index('};')].replace(',', ' ').split()); m = Machine(); m.run(code, 0, len(code), None); need(r.returncode == 0 and m.root['d'] == 2 and 'film_one[]' in h, 'the header holds the common part and the script')
print('all right' if not failed else f'{failed} wrong'); sys.exit(failed != 0)
