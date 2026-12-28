"""How the names of a disc image are spelled when it has two lists (launcher/src/sources.cpp, Image::open):  python tests/disc_names/disc_names_test.py [--mutate]        needs no game, Windows only, half a minute
The first list (ISO 9660) may have capitals only. The second one (Joliet, UTF-16) has the names as they were written, and a game that compares the names it lists needs those. The images are made here."""
import os, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
K = Path(__file__).resolve().parents[2]; T = Path(tempfile.mkdtemp(prefix='names_')); G = T / 'game'; shutil.copytree(K / 'template', G); os.environ['PORT_GAME'] = str(G); sys.path.insert(0, str(K / 'tools')); import game_file, where
ENV = dict(os.environ) | dict(l.split('=', 1) for l in subprocess.run(f'"{where.VCVARS}" >nul && set', shell=True, capture_output=True, text=True).stdout.splitlines() if '=' in l)
both = lambda f, v: struct.pack('<' + f, v) + struct.pack('>' + f, v)
FILES = {'PS3_DISC.SFB': b'disc', 'PS3_GAME/PARAM.SFO': b'words', 'PS3_GAME/USRDIR/Movies/00_Intro.bik': b'film', 'PS3_GAME/USRDIR/Movies/01_Two.bik': b'second film', 'PS3_GAME/USRDIR/Größe.txt': b'letters', 'PS3_GAME/USRDIR/English(US)/One.bnk': b'voice'}
def make(to, second=True, move=None, damage=None, only=()):            # move: this file lies elsewhere in the second list. damage: changes the finished image. only: names that only the second list has
    parts, count = {}, [24]
    def add(b): at = count[0]; parts[at] = b; count[0] += max(1, -(-len(b) // 2048)); return at
    at = {n: (add(d), len(d)) for n, d in FILES.items()}; more = {n: (add(b'other'), 5) for n in only}
    def entry(name, a, size, flags): e = both('I', a) + both('I', size) + bytes(7) + bytes([flags, 0, 0]) + both('H', 1) + bytes([len(name)]) + name; e += b'\0' * (len(e) % 2); return bytes([len(e) + 2, 0]) + e
    def folder(files, word):
        here = {}; [here.setdefault(n.split('/')[0], {}).__setitem__(n.partition('/')[2], x) for n, x in files.items()]; b = entry(b'\0', 0, 2048, 2) + entry(b'\1', 0, 2048, 2)
        for n, x in sorted(here.items()): b += entry(word(n), *folder(x, word), 2) if '' not in x else entry(word(n + ';1'), *x[''], 0)
        b = b.ljust(-(-len(b) // 2048) * 2048, b'\0'); return add(b), len(b)
    def head(kind, root, joliet=False): h = bytearray(2048); h[:7] = bytes([kind]) + b'CD001\1'; h[88:91] = b'%/E' if joliet else b'\0\0\0'; r = entry(b'\0', *root, 2); h[156:156 + len(r)] = r; return bytes(h)
    def plain(n): return n.upper().encode('ascii', 'replace').replace(b'?', b'_')
    parts[16] = head(1, folder(at, plain)); k = 17
    if second:
        two = dict(at) | more
        if move: two[move] = (add(b'not the same'), 12)
        root = folder(two, lambda n: n.encode('utf-16-be')); parts[17] = head(2, root, True); k = 18
        if damage == 'list': parts[root[0]] = b'\x30' + b'\xff' * 2047
        if damage == 'name': parts[root[0]] = parts[root[0]].replace('PS3_DISC'.encode('utf-16-be'), b'\xd8\x00' * 8)
        if damage == 'kind': parts[17] = head(2, root)                  # a second list that is not Joliet
    parts[k] = b'\xffCD001\1'; b = bytearray(count[0] * 2048)
    for a, d in parts.items(): b[a * 2048:a * 2048 + len(d)] = d
    to.write_bytes(b); return to
def build(to, source):
    to.mkdir(exist_ok=True); made = G / 'made'; r = subprocess.run([where.CLANG_CL, '-nologo', '-std:c++20', '-O1', '-EHsc', '-MT', '-w', '-DUNICODE', '-D_UNICODE', '-DNOMINMAX', '-D_CRT_SECURE_NO_WARNINGS', f'-I{K}/launcher/src', f'-I{K}/launcher/shared', f'-I{K}/runtime/src', f'-I{made}', f'-Fo{to}/', f'-Fe{to}/names.exe', str(Path(__file__).with_name('names.cpp')), str(source), f'{K}/launcher/src/packages.cpp', f'{K}/runtime/src/game_file.cpp', f'{made}/game_text.cpp', '-link', '-entry:wmainCRTStartup', '-subsystem:console', 'user32.lib', 'shell32.lib', 'ole32.lib', 'advapi32.lib', 'bcrypt.lib'], env=ENV, capture_output=True, text=True, errors='replace')
    if r.returncode: sys.exit(r.stdout[-3000:] + r.stderr[-2000:])
    return to / 'names.exe'
CAPITALS = {n.upper().replace('Ö', '_').replace('ß', '_').replace('SSE', '_E') if 'Gr' in n else n.upper(): d for n, d in FILES.items()}
def look(exe, image):
    r = subprocess.run([exe, image], capture_output=True, timeout=20); t = r.stdout.decode('utf8', 'replace').replace('\r', ''); return {'stopped': str(r.returncode)} if r.returncode else {l.split('|')[0]: l.split('|')[2].encode() for l in t.splitlines()[1:]} if t.startswith('end ') else {'said': t}
def wrong(exe, d):
    d.mkdir(exist_ok=True); first = look(exe, make(d / 'one.iso', second=False)); w = []; say = lambda ok, what, got: ok or w.append(f'{what}: {got}')
    say(len(first) == len(FILES) and list(first.values()) == [first[k] for k in first] and set(first.values()) == set(FILES.values()) and 'PS3_GAME/USRDIR/MOVIES/00_INTRO.BIK' in first, 'one list: its names', first); odd = 'PS3_GAME/USRDIR/Größe.txt'; other = next((n for n in first if first[n] == b'letters'), '')
    right = {n: b for n, b in FILES.items() if n != odd} | {other: b'letters'}      # a name that the first list had to change is not the same name: it stays as it is there
    got = look(exe, make(d / 'two.iso')); say(got == right, 'two lists: the spelling of the second', got)
    got = look(exe, make(d / 'more.iso', only=['PS3_GAME/USRDIR/Extra.txt'])); say(got == right, 'a file of the second list alone is not taken', got)
    m = 'PS3_GAME/USRDIR/Movies/00_Intro.bik'; got = look(exe, make(d / 'moved.iso', move=m)); say(got == {n: b for n, b in right.items() if n != m} | {'PS3_GAME/USRDIR/Movies/00_INTRO.BIK': b'film'}, 'other data under the same name: name and data of the first, in the folder as its neighbours have it', got)
    for x in ('list', 'kind'): got = look(exe, make(d / f'{x}.iso', damage=x)); say(got == first, f'second list damaged ({x}): the first one counts', got)
    got = look(exe, make(d / 'name.iso', damage='name')); say(got.get('PS3_DISC.SFB') == b'disc' and len(got) == len(FILES), 'a damaged name: the one of the first list', got); return w
MUTANTS = [('the second list is not read', 'if (v[0] != 2 ||', 'if (true ||'), ('names are taken as bytes', 'wide = true;', ''), ('data is not compared', "|| i->second->bytes != f.bytes || i->second->pieces[0].at != f.pieces[0].at", ''), ('any second list counts', "|| v[88] != '%' || v[89] != '/'", ''), ('the second list alone counts', 'files.swap(first); end = last;', 'end = last;'), ('folders of other files stay in capitals', 'f->path.replace(0, k, i->second);', ''), ('a damaged second list is an error', 'if (!whole) break;', 'if (!whole) return false;')]
S = K / 'launcher/src/sources.cpp'; game_file.make(G, G / 'made'); text = S.read_text('utf8')
if w := wrong(build(T / 'exe', S), T / 'images'): print('\n'.join(w)); sys.exit('WRONG')
print('disc names: all right')
if '--mutate' in sys.argv:
    def planted(x):
        i, (what, a, b) = x; assert text.count(a) == 1, what; d = T / f'm{i}'; d.mkdir(); (d / 'sources.cpp').write_text(text.replace(a, b), 'utf8'); return what, bool(wrong(build(d / 'exe', d / 'sources.cpp'), d / 'images'))
    with ThreadPoolExecutor(3) as e: R = list(e.map(planted, enumerate(MUTANTS)))
    [print(('noticed   ' if ok else 'NOT NOTICED  ') + what) for what, ok in R]
    if not all(ok for _, ok in R): sys.exit(1)
shutil.rmtree(T, ignore_errors=True)
