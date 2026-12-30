"""Card programs in files that are one stream of zlib, or many of them, behind a head of the game's own ([pictures] packed in game.txt):   python ../kit/tests/small/packed_test.py [--mutate]
Made-up files and programs, nothing of any game, no graphics card. Python's zlib is the measure. --mutate plants mistakes in a copy of programs.cpp; every one has to be noticed."""
import random, re, struct, subprocess, sys, tempfile, zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
H = Path(__file__).resolve().parent; K = H.parents[1]; sys.path.insert(0, str(K / 'tools')); import where
MISTAKES = [
    ('constexpr size_t kBack = 32 << 10;', 'constexpr size_t kBack = 32000;'), ('if (take && end - o < 258 && !slide())', 'if (take && end - o < 200 && !slide())'), ('if (take && (size_t)(end - o) < n && !slide()) return true;', ''),
    ('return !b.over && sum == (y1 << 16 | x1);', 'return !b.over;'), ('wanted = (*take)(', '(*take)('),
    ('at = last ? n : std::max(at, n - std::min<size_t>(n, 2)); break;', 'at = n; break;'), ('if (n - at < 32) { if (last) at = n; break; }', 'if (n - at < 32) { at = n; break; }'), ('else if (whole && !last) break; else at++;', 'else at++;'), ('else if (whole && !last) break; else at++;', 'else if (whole) break; else at++;'),
    ('at + 6 >= d.size() || (!streams && most == kChance && at >= kFirst)', 'at + 6 >= d.size() || at'), ('(!streams && most == kChance && at >= kFirst)', 'at >= kFirst / 5'), ('(!streams && most == kChance && at >= kFirst)', 'false'), ('most == kChance && at >= kFirst', 'at >= kFirst'), ('if (streams && most > kChance) {', 'if (false) {'), ('at += used - 1; continue;', 'break;'), ('at += used - 1; continue;', 'at += used + 1; continue;'), ('at += used - 1; continue;', 'at += used + 60; continue;'), ('if (used) *used = (size_t)(b.p - from) - b.count / 8;', 'if (used) *used = (size_t)(b.p - from);'), ('if (streams && out > kChance) { damaged++; continue; }', ''), ('if (damaged) why', 'if (false) why'), ('to.resize(had);', ''), ('if (!streams && out > most) {', 'if (false) {'), ('if (!good && take) hand();', ''), ('memcpy(o, b.p, there); o += there; return false;', 'return false;'), ('if (b.past() || back >', 'if (b.over || back >'), ('if (x < 0 || b.past())', 'if (x < 0 || b.over)'), ('to.insert(to.end(), kept.begin(), kept.end()); why', 'why'), ('damaged++; to.insert(to.end(), kept.begin(), kept.end());', 'damaged++;'), ('if (!streams && out > most) {', 'if (!streams && out) {'),
    ('std::any_of(packed.begin()', 'std::all_of(packed.begin()'), ('!_stricmp(n.c_str() + n.size() - e.size(), e.c_str())', '!strcmp(n.c_str() + n.size() - e.size(), e.c_str())')]
def fnv(b):
    h = 14695981039346656037
    for x in b: h = (h ^ x) * 1099511628211 & (1 << 64) - 1
    return h
def text(x, kind, n):
    t = bytearray(x.randbytes(n))
    if not kind:
        for i in range(15, n, 16): t[i] = t[i] & 0xFE | (i + 1 == n)
    return bytes(t)
def newer(x, kind, n): t = text(x, kind, n); return b'CGB\0' + bytes(4) + struct.pack('>HBB', n, kind, 3) + bytes(20) + t, (kind, t)
def older(x, kind, n): t = text(x, kind, n); return struct.pack('>8I', 0x1B5B + kind, 6, 80 + n, 1, 32, 32, n, 80) + (struct.pack('>IIIHHHBBBB', n // 16, 0xC02F, 0, 1, 1, 0, 5, 0, 0, 0) + bytes(6)).ljust(48, b'\0') + t, (kind, t)
def build(t, source, name):
    F = ['-nologo', '-std:c++20', '-O1', '-EHsc', '-arch:AVX2', '-D_CRT_SECURE_NO_WARNINGS', '-w', *(f'-I{K / x}' for x in ('runtime/src', 'runtime/include', 'third_party'))]
    (t / name).mkdir(exist_ok=True)
    r = subprocess.run([str(where.CLANG_CL), *F, str(H / 'packed.cpp'), str(source), f'-Fo{t / name}/', f'-Fe{t / name}.exe'], capture_output=True, text=True, errors='replace'); return None if r.returncode else t / f'{name}.exe', r.stdout + r.stderr
def material(t):
    """The files, and what has to be said about them"""
    x = random.Random(11); d = t / 'files'; (d / 'deep').mkdir(parents=True); want = set(); found = lambda *p: want.update((k, len(b), fnv(b)) for k, b in p); streams = {}
    # 1: 5 MB of programs of both forms close together, with things that only look like one, so that the borders of the pieces fall into programs, heads and marks
    big = b''; junk = lambda n: bytes(x.choices(b'\0\0\x1b\x5b\x5cCGB', k=n))
    while len(big) < 5 << 20: b, p = x.choice((newer, older))(x, x.randrange(2), 16 * x.randrange(1, 300)); found(p); big += b + junk(x.randrange(0, 40)) + (b'\0\0\x1b\x5c' + bytes(30) if x.random() < .1 else b'') + b'\1'
    c = zlib.compressobj(1); head = b'made up\0' + x.randbytes(20); (d / 'one.ff').write_bytes(head + c.compress(big) + c.flush() + bytes(12))
    # 2: another ending, in capitals, below a folder; in the head stands something that looks like the beginning of a stream; stored blocks; the last program ends with the file
    b, p = older(x, 1, 640); found(p); (d / 'deep/two.PACK').write_bytes(b'\x78\x9c\x78\xda\x78\x01head' + zlib.compress(x.randbytes(1 << 21) + b, 0))
    # 3: a program whose end is missing, with a whole one inside what would be its text
    b, p = newer(x, 1, 160); found(p); long = older(x, 1, 16000)[0]; (d / 'three.ff').write_bytes(zlib.compress(b'x' * 99 + long[:200] + b + bytes(5)))
    # 4: damaged near its end; 5: not packed; 6: an ending that nobody named
    b, p = newer(x, 0, 320); found(p); z = bytearray(zlib.compress(b + x.randbytes(200000))); z[-1] ^= 1; (d / 'four.ff').write_bytes(z); (d / 'five.ff').write_bytes(b'nothing of the kind ' * 400); (d / 'six.fff').write_bytes(zlib.compress(newer(x, 0, 480)[0]))
    # 7 and 8: broken in the first piece, and in the third one. What lies before the break is found. 9: in the head stands a stream of 200 KB with a program that breaks off; both count, and it is told
    for name, n in (('seven', 600000), ('eight', 2500000)): b, p = newer(x, 1, 480); found(p); (d / f'{name}.ff').write_bytes(zlib.compress(x.randbytes(n) + b + x.randbytes(200000))[:-100000])
    b, p = newer(x, 1, 800); found(p); b2, p = newer(x, 1, 320); found(p); (d / 'nine.ff').write_bytes(zlib.compress(b2 + bytes(200000))[:-20] + zlib.compress(b + x.randbytes(5000)))
    # 10: two broken streams one behind the other. The longer one, the first, is the file's; what lies in the short one does not count
    b, p = newer(x, 0, 640); found(p); (d / 'ten.ff').write_bytes(zlib.compress(b + bytes(200000))[:-20] + zlib.compress(newer(x, 1, 320)[0] + x.randbytes(3000))[:-20])
    # 11: broken inside a stored block, right behind a program that lies in this block
    b, p = newer(x, 1, 560); found(p); (d / 'eleven.ff').write_bytes(zlib.compress(x.randbytes(140000) + b + x.randbytes(40000), 0)[:-35000])
    # 12 and 13: many streams one behind the other, the first behind a table of 60 KB, with zeros, noise or nothing between them: every program counts. In the second file one breaks off after 100 KB with a program in it, which counts, and one after a few bytes; what stands behind them is still found. 14: the first stream comes too late
    for name, broken in (('row', False), ('many', True)):
        parts = [x.randbytes(60000)]
        for i in range(12):
            b, p = (newer, older)[i % 2](x, i // 2 % 2, 480 + 16 * i); found(p); parts += [zlib.compress(b + x.randbytes(3000), (1, 6, 9, 0)[i % 4]), (bytes(100), x.randbytes(700), b'')[i % 3]]
            if broken and i == 4: b, p = newer(x, 1, 720); found(p); parts += [zlib.compress(bytes(b'word and word again ' * 4000) + b + bytes(x.choices(b'abcdefgh', k=150000)))[:-20000]]
            if broken and i == 7: parts += [zlib.compress(x.randbytes(900))[:300]]
        (d / f'{name}.ff').write_bytes(b''.join(parts))
    # 15: the first piece is longer than the place where the search for a first one ends, and damaged. The others are still found, and what lay before the break
    b, p = newer(x, 1, 816); found(p); b2, p = older(x, 0, 832); found(p); (d / 'front.ff').write_bytes(zlib.compress(b + x.randbytes(400000))[:-9000] + bytes(9000) + zlib.compress(b2 + x.randbytes(900)))
    (d / 'late.ff').write_bytes(bytes(300 << 10) + zlib.compress(newer(x, 1, 960)[0]))
    # a piece ends at each place of a head and just before it. Stored blocks of 65535 bytes: 16 of them fill the window, there the first piece ends
    def stored(p): return b'\x78\x01' + b''.join(struct.pack('<BHH', i + 65535 >= len(p), len(p[i:i + 65535]), len(p[i:i + 65535]) ^ 0xFFFF) + p[i:i + 65535] for i in range(0, len(p), 65535)) + struct.pack('>I', zlib.adler32(p))
    for k in range(84): b, p = (newer, older)[k % 2](x, k // 2 % 2, 160 + 16 * k); found(p); (d / f'edge{k}.ff').write_bytes(stored(bytes(16 * 65535 - k // 2) + b + bytes(65535)))
    # streams by themselves: how they are packed, repeats that reach back nearly 32 KB and are 258 long, across the border of a piece
    far = x.randbytes(32344); repeats = far * 90      # with this length a repeat of 258 bytes meets a rest of 230 in the window
    plain = {'text': bytes(x.choices(b'abcdefgh \n', k=2500000)), 'far': repeats, 'zeros': bytes(3000001), 'noise': x.randbytes(1500000), 'none': b''}
    for name, p in plain.items():
        for level in (0, 1, 9) if name != 'none' else (6,): f = t / f'{name}{level}.z'; f.write_bytes(zlib.compress(p, level)); streams[f] = ('right', len(p), fnv(p))
    f = t / 'short.z'; f.write_bytes(zlib.compress(plain['text'])[:-300]); streams[f] = ('wrong', None, plain['text'])
    (t / 'cuts.bin').write_bytes(zlib.compress(bytes(x.choices(b'abcdefgh \n', k=300)) * 3 + bytes(x.choices(b'abcdefgh \n', k=2500)))); return d, want, streams
def test(exe, m):
    d, want, streams = m; bad = []; right = lambda ok, what: ok or bad.append(what)
    def said(*a):
        try: return subprocess.run([str(exe), *map(str, a)], capture_output=True, text=True, errors='replace', timeout=20).stdout
        except subprocess.TimeoutExpired: return 'not done in time'
    o = said(d, '.ff', '.pack'); got = [(k == 'fragment', int(n), int(h, 16)) for k, n, h in re.findall(r'(?m)^(vertex|fragment) (\d+) (\w+)', o)]; trouble = re.findall(r'(?m)^trouble (.*)', o)
    right(set(got) == want and len(got) == len(want), f'{len(got)} programs, {len(want)} are there, {len(set(got) ^ want)} differ'); right(sorted(re.sub(r'.*[/\\]', '', l) for l in trouble) == ['eight.ff: is damaged', 'eleven.ff: is damaged', 'five.ff: is not packed with zlib', 'four.ff: is damaged', 'front.ff: 1 of its pieces are damaged', 'late.ff: is not packed with zlib', 'many.ff: 1 of its pieces are damaged', 'nine.ff: 1 of its pieces are damaged', 'seven.ff: is damaged', 'ten.ff: is damaged'], f'troubles: {trouble}'); right('files 98' in o, 'the files: ' + o[-60:]); right(said(d).startswith('files 0'), 'no ending is named')
    for f, (how, n, h) in streams.items():
        o = said('--pieces', f).split(); right(len(o) == 4 and o[0] == how and ((int(o[1]), int(o[2], 16)) == (n, h) if n is not None else int(o[1]) > len(h) - 5000 and int(o[2], 16) == fnv(h[:int(o[1])])), f'{f.name}: {o}'); right(n is None or n < 2 << 20 or int(o[3]) > 1, f'{f.name}: not in pieces')
    o = said('--enough', next(iter(streams))).split(); right(len(o) == 4 and o[0] == 'right' and o[3] == '1', f'told to stop: {o}'); o = said('--cuts', d.parent / 'cuts.bin').split(); right(len(o) == 4 and o[2:] == ['3400', '0'] and int(o[1]) > 500, f'cut off at every byte: {o}'); return bad, 5 + len(streams)
if __name__ == '__main__':
    source = K / 'runtime/src/programs.cpp'; s = source.read_text('utf8')
    with tempfile.TemporaryDirectory() as t:
        t = Path(t); m = material(t); exe, e = build(t, source, 'right')
        if not exe: sys.exit(e[:2000])
        bad, n = test(exe, m); print(f'{n} checks, {len(bad)} wrong', *bad, sep='\n  '); missed = 0
        if '--mutate' in sys.argv and not bad:
            def one(i):
                a, b = MISTAKES[i]
                if s.count(a) != 1: return f'is there {s.count(a)} times'
                f = t / f'm{i}.cpp'; f.write_text(s.replace(a, b), 'utf8'); exe, e = build(t, f, f'm{i}'); return 'does not compile' if not exe else 'noticed' if test(exe, m)[0] else 'MISSED'
            with ThreadPoolExecutor(4) as p:
                for (a, b), r in zip(MISTAKES, p.map(one, range(len(MISTAKES)))): missed += r != 'noticed'; r != 'noticed' and print(f'  {r}: {a[:90]}')
            print(f'{len(MISTAKES)} mistakes, {missed} not noticed')
    sys.exit(bool(bad or missed))
