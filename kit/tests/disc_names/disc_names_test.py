"""How the names of a disc image are spelled when it has two lists (launcher/src/sources.cpp, Image::open):  python tests/disc_names/disc_names_test.py [--mutate]        needs no game, Windows only, half a minute
The first list (ISO 9660) may have capitals only. The second one (Joliet, UTF-16) has the names as they were written, and a game that compares the names it lists needs those. The images are made here."""
import os, random, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
K = Path(__file__).resolve().parents[2]; T = Path(tempfile.mkdtemp(prefix='names_')); G = T / 'game'; shutil.copytree(K / 'template', G); os.environ['PORT_GAME'] = str(G); sys.path[:0] = [str(K / 'tools'), str(Path(__file__).parent)]; import game_file, where, made_chd
needs = (G / 'game.txt').read_text('utf8').splitlines(); i = next(k for k, l in enumerate(needs) if l.startswith('; needed = ')); needs[i] = 'needed = PS3_GAME/USRDIR/Sounds/VOICE.ENGLISH.PWS\nborrowed = PS3_GAME/USRDIR/Sounds/OTHER.PWS > PS3_GAME/USRDIR/Sounds/WORDS.PWS\nblank = 1000 PS3_GAME/USRDIR/Sounds/WORDS.PWS\nblank = 1000 PS3_GAME/USRDIR/Sounds/Music.one.PWS\nblank = 8 PS3_GAME/ICON0.PNG\nborrowed = PS3_GAME/USRDIR/Two.wad > PS3_GAME/USRDIR/One.wad'; (G / 'game.txt').write_text('\n'.join(needs) + '\n', 'utf8'); ID = next(l.split('=')[1].split(';')[0].strip() for l in needs if l.startswith('title_id'))
def sfo(**v):
    keys = texts = b''; rows = []
    for k, x in sorted(v.items()): x = x.encode() + b'\0'; rows.append(struct.pack('<HHIII', len(keys), 0x204, len(x), len(x), len(texts))); keys += k.encode() + b'\0'; texts += x
    keys += bytes(-len(keys) % 4); at = 20 + 16 * len(rows); return struct.pack('<4sIIII', b'\0PSF', 0x101, at, at + len(keys), len(rows)) + b''.join(rows) + keys + texts
ENV = dict(os.environ) | dict(l.split('=', 1) for l in subprocess.run(f'"{where.VCVARS}" >nul && set', shell=True, capture_output=True, text=True).stdout.splitlines() if '=' in l)
both = lambda f, v: struct.pack('<' + f, v) + struct.pack('>' + f, v)
LONG = 'long.name' + 'x' * 62 + '.bik'      # the second list holds 64 letters of a name
FILES = {'PS3_DISC.SFB': b'disc', 'PS3_GAME/PARAM.SFO': sfo(CATEGORY='DG', TITLE='A game', TITLE_ID=ID), 'PS3_GAME/USRDIR/EBOOT.BIN': b'SCE\0', 'PS3_GAME/ICON0.PNG': b'icon', 'PS3_GAME/USRDIR/One.wad': b'one', 'PS3_GAME/USRDIR/Two.wad': b'two', 'PS3_GAME/USRDIR/Sounds/WORDS.PWS': b'words', 'PS3_GAME/USRDIR/Sounds/OTHER.PWS': b'other words', 'PS3_GAME/USRDIR/Sounds/Music.one.PWS': b'tune', 'PS3_GAME/USRDIR/Movies/00_Intro.bik': b'film', 'PS3_GAME/USRDIR/Movies/01_Two.bik': b'second film', 'PS3_GAME/USRDIR/Größe.txt': b'letters', 'PS3_GAME/USRDIR/English(US)/One.bnk': b'voice', 'PS3_GAME/USRDIR/Sounds/VOICE.ENGLISH.PWS': b'two dots', 'PS3_GAME/USRDIR/Sounds/' + LONG: b'long', 'PS3_GAME/USRDIR/Sounds/twin.one.a': b'same', 'PS3_GAME/USRDIR/Sounds/twin.two.a': b'same', 'PS3_GAME/USRDIR/Sounds/empty.one.a': b''}
SHARED = {'PS3_GAME/USRDIR/Sounds/twin.two.a': 'PS3_GAME/USRDIR/Sounds/twin.one.a'}      # these two lie at the same place of the image
def make(to, second=True, move=None, damage=None, only=(), without=()):            # move: this file lies elsewhere in the second list. damage: changes the finished image. only: names that only the second list has
    parts, count = {}, [24]
    def add(b): at = count[0]; parts[at] = b; count[0] += max(1, -(-len(b) // 2048)); return at
    at = {n: (add(d), len(d)) for n, d in FILES.items() if n not in SHARED and n not in without}; at |= {n: at[o] for n, o in SHARED.items()}; at = {n: at[n] for n in FILES if n not in without}; more = {n: (add(b'other'), 5) for n in only}
    def entry(name, a, size, flags): e = both('I', a) + both('I', size) + bytes(7) + bytes([flags, 0, 0]) + both('H', 1) + bytes([len(name)]) + name; e += b'\0' * (len(e) % 2); return bytes([len(e) + 2, 0]) + e
    def folder(files, word):
        here = {}; [here.setdefault(n.split('/')[0], {}).__setitem__(n.partition('/')[2], x) for n, x in files.items()]; b = entry(b'\0', 0, 2048, 2) + entry(b'\1', 0, 2048, 2)
        for n, x in sorted(here.items()): b += entry(word(n), *folder(x, word), 2) if '' not in x else entry(word(n + ';1'), *x[''], 0)
        b = b.ljust(-(-len(b) // 2048) * 2048, b'\0'); return add(b), len(b)
    def head(kind, root, joliet=False): h = bytearray(2048); h[:7] = bytes([kind]) + b'CD001\1'; h[88:91] = b'%/E' if joliet else b'\0\0\0'; r = entry(b'\0', *root, 2); h[156:156 + len(r)] = r; return bytes(h)
    def plain(n): body, v = (n.upper().encode('ascii', 'replace').replace(b'?', b'_').partition(b';')[::2]); a, dot, z = body.rpartition(b'.'); return a.replace(b'.', b'_') + dot + z + (b';' + v if v else b'')      # one dot, as the standard has it
    parts[16] = head(1, folder(at, plain)); k = 17
    if second:
        two = dict(at) | more
        if move: two[move] = (add(b'not the same'), 12)
        root = folder(two, lambda n: n.partition(';')[0][:64].encode('utf-16-be') + b'\0;\0001' * (';' in n)); parts[17] = head(2, root, True); k = 18
        if damage == 'list': parts[root[0]] = b'\x30' + b'\xff' * 2047
        if damage == 'name': parts[root[0]] = parts[root[0]].replace('PS3_DISC'.encode('utf-16-be'), b'\xd8\x00' * 8)
        if damage == 'kind': parts[17] = head(2, root)                  # a second list that is not Joliet
    parts[k] = b'\xffCD001\1'; b = bytearray(count[0] * 2048)
    for a, d in parts.items(): b[a * 2048:a * 2048 + len(d)] = d
    to.write_bytes(b); return to
CHD = [T / 'chd.obj', T / 'libchdr.obj']
def build_chd(to, source):                                             # the reader of packed images; libchdr only once
    for o, f in ((to, source), (CHD[1], K / 'third_party/libchdr/all.c')):
        if not o.exists() and (r := subprocess.run([where.CLANG_CL, '-nologo', '-O1', '-MT', '-w', '-D_CRT_SECURE_NO_WARNINGS', f'-I{K}/third_party', f'-I{K}/launcher/src', '-c', str(f), f'-Fo{o}'], env=ENV, capture_output=True, text=True, errors='replace')).returncode: sys.exit(r.stdout[-3000:] + r.stderr[-2000:])
def build(to, source, finder=None, chd=None):
    to.mkdir(exist_ok=True); made = G / 'made'; r = subprocess.run([where.CLANG_CL, '-nologo', '-std:c++20', '-O1', '-EHsc', '-MT', '-w', '-DUNICODE', '-D_UNICODE', '-DNOMINMAX', '-D_CRT_SECURE_NO_WARNINGS', f'-I{K}/launcher/src', f'-I{K}/launcher/shared', f'-I{K}/runtime/src', f'-I{made}', f'-Fo{to}/', f'-Fe{to}/names.exe', str(Path(__file__).with_name('names.cpp')), str(source), str(finder or f'{K}/launcher/src/finder.cpp'), f'{K}/launcher/src/one_folder.cpp', f'{K}/launcher/src/options.cpp', f'{K}/launcher/src/packages.cpp', f'{K}/runtime/src/game_file.cpp', f'{made}/game_text.cpp', str(chd or CHD[0]), str(CHD[1]), '-link', '-entry:wmainCRTStartup', '-subsystem:console', 'user32.lib', 'shell32.lib', 'ole32.lib', 'advapi32.lib', 'bcrypt.lib'], env=ENV, capture_output=True, text=True, errors='replace')
    if r.returncode: sys.exit(r.stdout[-3000:] + r.stderr[-2000:])
    return to / 'names.exe'
def look(exe, image):
    r = subprocess.run([exe, image], capture_output=True, timeout=20); t = r.stdout.decode('utf8', 'replace').replace('\r', ''); return {'stopped': str(r.returncode)} if r.returncode else {l.split('|')[0]: l.split('|')[2].encode() for l in t.splitlines()[1:]} if t.startswith('end ') else {'said': t}
def checked(exe, p): return subprocess.run([exe, '--check', p], capture_output=True, timeout=20).stdout.decode('utf8', 'replace').strip()
def found(exe, d):                                                     # which of several copies the setup takes: the whole one, else the one that lacks the fewest files, also when it lies deeper
    shutil.rmtree(d, ignore_errors=True); S = 'PS3_GAME/USRDIR/Sounds/'; w = []
    def copy(at, *without): [((at / n).parent.mkdir(parents=True, exist_ok=True), (at / n).write_bytes(b)) for n, b in FILES.items() if n not in without]
    def find(): return subprocess.run([exe, '--find', d], capture_output=True, timeout=60).stdout.decode('utf8', 'replace').strip()
    copy(d / 'A', S + 'Music.one.PWS', S + 'WORDS.PWS'); copy(d / 'x/B', 'PS3_GAME/ICON0.PNG'); got = find(); got == 'B|1|0|You can go on. For the whole game, copy your disc again.' or w.append(f'two that lack files: {got}')
    copy(d / 'x/y/C'); got = find(); got == 'C|0|0|' or w.append(f'a whole one among them: {got}'); copy(d / 'x/y/D'); got = find(); got == 'C|0|1|' or w.append(f'two whole ones: {got}'); return w
def incomplete(exe, d):                                                # a file without which the game stands still at its title
    V = 'PS3_GAME/USRDIR/Sounds/VOICE.ENGLISH.PWS'; w = []; say = lambda ok, what, got: ok or w.append(f'{what}: {got}'); got = checked(exe, make(d / 'whole.iso')); say(got.startswith('yes '), 'a whole image', got)
    say('not complete' not in got, 'a whole image: nothing is missing', got); got = checked(exe, make(d / 'lacks.iso', without=[V])); say(got.startswith('no ' + V + ' is missing or empty: the disc image'), 'an image without the needed file', got); got = checked(exe, make(d / 'renamed.iso', second=False)); say(got.startswith('yes ') and 'not complete' not in got, 'an image that has it with one dot only', got)
    f = d / 'folder'
    def folder(without=(), **moved): shutil.rmtree(f, ignore_errors=True); [((f / n).parent.mkdir(parents=True, exist_ok=True), (f / n).write_bytes(b)) for n, b in FILES.items() if n not in without]; return checked(exe, f)
    got = folder(); say(got.startswith('yes ') and 'not complete' not in got, 'a whole folder', got); p = f / V; p.rename(p.with_name('VOICE_ENGLISH.PWS')); got = checked(exe, f); say(got.startswith('yes ') and 'not complete' not in got, 'a folder that has it with one dot only', got)
    p.with_name('VOICE_ENGLISH.PWS').unlink(); got = checked(exe, f); say(got.startswith('no ' + V + ' is missing or empty: the copy'), 'a folder without the needed file', got); S = 'PS3_GAME/USRDIR/Sounds/'
    for kind, look_at in (('folder', folder), ('image', lambda without: checked(exe, make(d / 'part.iso', without=without)))):
        for gone, words in (([S + 'WORDS.PWS'], 'takes the place of WORDS.PWS.'), ([S + 'WORDS.PWS', S + 'OTHER.PWS'], 'missing in the game: WORDS.PWS.'), ([S + 'Music.one.PWS'], 'missing in the game: Music.one.PWS.'), (['PS3_GAME/ICON0.PNG'], 'missing in the game: ICON0.PNG.'), (['PS3_GAME/USRDIR/One.wad'], 'takes the place of One.wad.')):
            got = look_at(gone); say(got.startswith('yes ') and 'not complete, but the game can be played' in got and words in got and got.count(gone[0].split('/')[-1]) == 1, f'{kind} without {gone}: allowed, and said', got)
        got = look_at(['PS3_GAME/USRDIR/One.wad', 'PS3_GAME/USRDIR/Two.wad']); say(got.startswith('no PS3_GAME/USRDIR/One.wad is missing, and so is'), f'{kind}: what could take its place is missing too', got)
        V2 = 'PS3_GAME/USRDIR/Sounds/Music.one.PWS'; kept = FILES[V2], FILES[V]; FILES[V2] = b''; got = look_at([]); say(got.startswith('yes ') and 'missing in the game: Music.one.PWS.' in got, f'{kind}: an empty file is as good as none', got); FILES[V2] = kept[0]; FILES[V] = b''; got = look_at([]); say(got.startswith('no ' + V + ' is missing or empty'), f'{kind}: a needed file is empty', got); FILES[V] = kept[1]
        boot = 'PS3_GAME/USRDIR/EBOOT.BIN'; kept = FILES[boot]; FILES[boot] = b'\1\2\3\4'; got = look_at([V2]); say(kind == 'folder' or (got.startswith('both This disc image is encrypted') and 'HELP' not in got), 'an encrypted image that lacks a file: not told to go on', got); FILES[boot] = kept
        got = look_at([S + 'OTHER.PWS']); say(got.startswith('yes ') and 'not complete' not in got, f'{kind}: a file that only stands in is missing: no word', got)
    return w
def large(d): kept = FILES['PS3_GAME/USRDIR/Two.wad'], FILES['PS3_GAME/ICON0.PNG']; r = random.Random(3); n = 3 << 15; some = lambda A, n: bytes(r.choices(A, k=n)); FILES['PS3_GAME/USRDIR/Two.wad'] = some(range(97, 123), n) + some(b'abcdefghijklmnop', n) + b''.join(b'aa' + some([*range(65, 91), *range(97, 123)], 2) for _ in range(n // 4)) + b''.join(some(b'xyz', 40) + b'c' * 984 for _ in range(n // 1024)) + bytes(range(33, 124)) * 900; FILES['PS3_GAME/ICON0.PNG'] = b'\0' + r.randbytes(n); d.mkdir(exist_ok=True); b = make(d / 'large.iso').read_bytes(); FILES['PS3_GAME/USRDIR/Two.wad'], FILES['PS3_GAME/ICON0.PNG'] = kept; return b      # made once: the planted mistakes run side by side
def packed(exe, d):                                                    # the same image as a CHD: the same names, the same bytes, the same words of the setup; and what is no CHD of ours
    d.mkdir(exist_ok=True); w = []; say = lambda ok, what, got: ok or w.append(f'{what}: {got}'); (d / 'whole.iso').write_bytes(b := LARGE); right = look(exe, d / 'whole.iso')
    say(len(right) == len(FILES) and len(right.get('PS3_GAME/USRDIR/Two.wad', b'')) > 300000, 'the image itself', len(right)); p = d / 'packed.chd'
    def put(b, name='packed.chd'): (d / name).write_bytes(b); return d / name
    for what in PACKED: x, used = PACKED[what]; put(x); say(all(used.values()), f'CHD, {what}: every way of packing is in it', used); got = look(exe, p); say(got == right, f'CHD, {what}', got if 'said' in got else {n for n in right if got.get(n) != right[n]}); got = checked(exe, p); say(got.startswith('yes ') and 'not complete' not in got, f'CHD, {what}: the setup takes it', got)
    got = look(exe, put(GOOD, 'in truth a chd.iso')); say(got == right, 'a CHD that is called .iso', got.get('said')); got = look(exe, put(b, 'in truth an iso.chd')); say(got == right, 'an image that is called .chd', got.get('said'))
    KIND, BAD = 'NOT OPENED: This CHD file is not one that can be used', 'NOT OPENED: This CHD file is damaged'; good = GOOD
    for what, x, words in (('of a CD', made_chd.pack(b, unit=512), KIND), ('needs another one', made_chd.pack(b, parent=b'x' * 20), KIND), ('cut off', good[:-900], BAD), ('only the beginning', good[:60], BAD), ('no image in it', made_chd.pack(bytes(1 << 17)), 'NOT OPENED: This file is not a disc image')): got = look(exe, put(x)); say(got.get('said', '').startswith(words), 'a CHD ' + what, got.get('said'))
    got = checked(exe, put(made_chd.pack(b[:-4096 * 20]))); say('its list of files cannot be read' in got, 'a CHD of an image that was cut off', got)
    r = random.Random(4)                    # one wrong bit in a packed block: noticed by its sum, never handed out as right
    def several(X):                                                    # some at a time
        with ThreadPoolExecutor(4) as e: return list(zip([i for i, _x in X], e.map(lambda k: look(exe, put(X[k][1], f'bad{k}.chd')), range(len(X)))))
    def spoil(i, to): x = bytearray(good); x[i] = to(x[i]); return i, x
    for i, got in several([spoil(r.randrange(200, len(good) - 4000), lambda v: v ^ 1 << r.randrange(8)) for _k in range(40)]):
        wrong_ = [n for n in got if n in right and got[n] not in (right[n], b'NOT READ')]; say(not wrong_ and 'stopped' not in got, f'one bit wrong at {i}', wrong_ or got)
    for i, got in several([spoil(r.randrange(0, 124) if k % 2 else r.randrange(len(good) - 900, len(good)), lambda v: r.randrange(256)) for k in range(60)]): say('stopped' not in got, f'head or table damaged at {i}', got)
    f = d / 'search'; (f / 'a').mkdir(parents=True, exist_ok=True); put(good, 'search/a/My Game.chd'); got = subprocess.run([exe, '--find', f], capture_output=True, timeout=60).stdout.decode('utf8', 'replace'); say(got.startswith('My Game.chd|0|0|'), 'found by itself in a folder', got); return w
SHOWN = {n: b.split(b'\0')[0] for n, b in FILES.items()}      # names.exe prints a file up to its first 0
def wrong(exe, d):
    d.mkdir(exist_ok=True); first = look(exe, make(d / 'one.iso', second=False)); w = []; say = lambda ok, what, got: ok or w.append(f'{what}: {got}')
    say(len(first) == len(SHOWN) and set(first.values()) == set(SHOWN.values()) and 'PS3_GAME/USRDIR/MOVIES/00_INTRO.BIK' in first, 'one list: its names', first); odd = [n for n in SHOWN if '/twin.' in n or '/empty.' in n or '/long.' in n]
    right = {n: b for n, b in SHOWN.items() if n not in odd} | {'PS3_GAME/USRDIR/Sounds/' + n.rpartition('/')[2].upper().replace('.', '_', 1): SHOWN[n] for n in odd}      # a name that the first list had to change comes from the second, by the place of the data. Not where two files share it, where there is none, or where the second list cut it off
    got = look(exe, make(d / 'two.iso')); say(got == right, 'two lists: the spelling of the second', got)
    got = look(exe, make(d / 'more.iso', only=['PS3_GAME/USRDIR/Extra.txt'])); say(got == right, 'a file of the second list alone is not taken', got)
    m = 'PS3_GAME/USRDIR/Movies/00_Intro.bik'; got = look(exe, make(d / 'moved.iso', move=m)); say(got == {n: b for n, b in right.items() if n != m} | {'PS3_GAME/USRDIR/Movies/00_INTRO.BIK': b'film'}, 'other data under the same name: name and data of the first, in the folder as its neighbours have it', got)
    for x in ('list', 'kind'): got = look(exe, make(d / f'{x}.iso', damage=x)); say(got == first, f'second list damaged ({x}): the first one counts', got)
    got = look(exe, make(d / 'name.iso', damage='name')); say(got.get('PS3_DISC.SFB') == b'disc' and len(got) == len(SHOWN), 'a damaged name: the one of the first list', got); return w + incomplete(exe, d) + found(exe, d / 'several')
MUTANTS = [('an incomplete copy is as good as a whole one', 'games.back().rank = 98;', ';'), ('how many files are missing does not count', 'x.found.missing != y.found.missing ?', 'false ?'), ('incomplete copies are offered as equally good', 'if (choice && !v[0].found.missing)', 'if (choice)'), ('the advice is lost', 'look.game.more = look.game.found.help;', ';'), ('needed files are not looked for', 'for (auto& k : game_file().needed) if (!there(k) &&', 'for (auto& k : game_file().needed) if (false && !there(k) &&'), ('nobody hears what is missing', 'f.warning = true; f.help = "You can go on. For', 'return true; f.help = "You can go on. For'), ('nothing left to take its place: taken all the same', 'if (x.what == Substitute::NONE) { f.message = k.path', 'if (false) { f.message = k.path'), ('a file is named twice', 'if (std::find(seen.begin(), seen.end(), k.path) != seen.end()) continue;', ''), ('an image is not asked for them', 'return q && q->bytes;', 'return true;'), ('an empty file of an image is taken', 'return q && q->bytes;', 'return q != nullptr;'), ('an encrypted image is told to go on', 'f.warning = false; f.help.clear(); f.missing = 0; ', ''), ('a folder is not asked for them', 'return size_of(r / fs::u8path(x)) > 0;', 'return true;'), ('an empty file of a folder is taken', 'return size_of(r / fs::u8path(x)) > 0;', 'return is_file(r / fs::u8path(x));'), ('a changed name stays changed', 'f->path = theirs[0]->path;', ''), ('shared data: the first name is taken', 'ours.size() == 1 && theirs.size() == 1', '!theirs.empty()'), ('empty files are taken for each other', 'f.bytes && ', ''), ('a damaged name is taken', ' && theirs[0]->path.find("\\xEF\\xBF\\xBD") == std::string::npos', ''), ('a name that was cut off is taken', ' && theirs[0]->path.size() >= ours[0]->path.size()', ''), ('the second list is not read', 'if (v[0] != 2 ||', 'if (true ||'), ('names are taken as bytes', 'wide = true;', ''), ('data is not compared', "|| place(*i->second) != place(f)", ''), ('any second list counts', "|| v[88] != '%' || v[89] != '/'", ''), ('the second list alone counts', 'files.swap(first); end = last;', 'end = last;'), ('folders of other files stay in capitals', 'f->path.replace(0, k, i->second);', ''), ('a damaged second list is an error', 'if (!whole) break;', 'if (!whole) return false;'),
           ('a CHD is not found by itself', 'if (ends(n, L".iso") || ends(n, L".chd")) {', 'if (ends(n, L".iso")) {'), ('only the name says that it is a CHD', '&& disc_chd_is(magic, 8))', '&& disc_chd_is(magic, 8) && p.extension() == ".chd")'), ('the length of the packed file counts', 'size = disc_chd_bytes(chd); }', '}'), ('the wrong reason', 'why == DISC_CHD_OTHER_KIND ?', 'false ?'),
           ('the difference to another CHD is taken', 'memcmp(h->parentsha1, none, sizeof none) ||', ''), ('a CD is taken', 'h->unitbytes != 2048 ||', ''), ('a block is never fetched anew', 'if (d->held != i) {', 'if (d->held == NONE) {'), ('a part of a block from its beginning', 'd->block + in, k)', 'd->block, k)'), ('a block that fails counts all the same', '!= CHDERR_NONE) return 0; d->held = i;', '== CHDERR_INVALID_FILE) return 0; d->held = i;'), ('read on behind the end', 'if (at > d->bytes || n > d->bytes - at) return 0;', 'if (at > d->bytes || n > d->bytes - at) { memset(to, 0, n); return 1; }')]
S = K / 'launcher/src/sources.cpp'; game_file.make(G, G / 'made'); build_chd(CHD[0], K / 'launcher/src/chd.c'); text = S.read_text('utf8'); finder = (K / 'launcher/src/finder.cpp').read_text('utf8'); chd = (K / 'launcher/src/chd.c').read_text('utf8')
LARGE = large(T / 'large'); PACKED = {what: (made_chd.pack(LARGE, **how), {} if how.get('plain') else dict(made_chd.used)) for what, how in (('lzma, zlib, huff, flac', {}), ('zstd', dict(ways=('zstd',))), ('large blocks', dict(hunk=32768)), ('blocks of one sector', dict(hunk=2048, ways=('zlib', 'zstd'))), ('not packed', dict(plain=True)))}; GOOD = PACKED['lzma, zlib, huff, flac'][0]
if w := wrong(exe := build(T / 'exe', S), T / 'images') + packed(exe, T / 'packed'): print('\n'.join(w)); sys.exit('WRONG')
print('disc names: all right')
if '--mutate' in sys.argv:
    def planted(x):
        i, (what, a, b) = x; d = T / f'm{i}'; d.mkdir(); here = [t.count(a) for t in (text, finder, chd)]; assert sorted(here) == [0, 0, 1], what; (d / 'sources.cpp').write_text(text.replace(a, b), 'utf8'); (d / 'finder.cpp').write_text(finder.replace(a, b), 'utf8'); (d / 'chd.c').write_text(chd.replace(a, b), 'utf8'); build_chd(d / 'chd.obj', d / 'chd.c'); exe = build(d / 'exe', d / 'sources.cpp', d / 'finder.cpp', d / 'chd.obj'); return what, bool(wrong(exe, d / 'images') or packed(exe, d / 'packed'))
    with ThreadPoolExecutor(6) as e: R = list(e.map(planted, enumerate(MUTANTS)))
    [print(('noticed   ' if ok else 'NOT NOTICED  ') + what) for what, ok in R]
    if not all(ok for _, ok in R): sys.exit(1)
shutil.rmtree(T, ignore_errors=True)
