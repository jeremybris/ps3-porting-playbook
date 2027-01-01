"""The hard disk of the player's RPCS3 (dev_hdd0), as the setup knows it: python tests/rpcs3_drive/rpcs3_drive_test.py [--mutate]        needs no game, Windows only, half a minute
Made-up files only. Which folder belongs to what was chosen, what in it is for this game, which one of several is taken; a game that lies on the hard disk as a whole; the licence that a bought program names. What the runtime takes from it: tests/brought."""
import os, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
H = Path(__file__).resolve().parent; K = H.parents[1]; sys.path.insert(0, str(K / 'tools')); import game_file, where
sys.stdout.reconfigure(encoding='utf-8'); ID = 'ABCD12345'; T = Path(tempfile.mkdtemp(prefix='drive_')); ENV = {k: v for k, v in os.environ.items() if not k.startswith(('TMX_', 'PORT_'))} | {'TMX_LOOK_ONLY_HERE': '1'}
def put(p, b=b'x'): p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(b)
def sfo(**v):
    keys = data = table = b''
    for k, x in sorted(v.items()): b = x.encode() + b'\0'; table += struct.pack('<HHIII', len(keys), 0x204, len(b), len(b), len(data)); keys += k.encode() + b'\0'; data += b
    return struct.pack('<4sIIII', b'\0PSF', 0x101, 20 + len(table), 20 + len(table) + len(keys), len(v)) + table + keys + data
def has(d, folder, version='', title=ID, kind='GD', **files):         # something that is installed in d
    put(d / 'game' / folder / 'PARAM.SFO', sfo(CATEGORY=kind, TITLE=title, TITLE_ID=title, **({'APP_VER': version} if version else {}))); [put(d / 'game' / folder / n, b) for n, b in files.items()]
def drive(d): (d / 'home/00000001/exdata').mkdir(parents=True); (d / 'game').mkdir(); return d
def program(content, kind=2, name=b'NPD\0'):                           # the open head of an encrypted one: a list of blocks at 0x100, the third is the one that names the licence
    b = struct.pack('>II', 1, 0x30) + bytes(0x28) + struct.pack('>II', 2, 0x40) + bytes(0x38) + struct.pack('>IIQ', 3, 0x90, 0) + name + struct.pack('>III', 1, kind, 1) + content.encode().ljust(48, b'\0') + bytes(0x40); return (b'SCE\0' + bytes(0x54) + struct.pack('>QQ', 0x100, len(b))).ljust(0x100, b'\0') + b
BOUGHT = f'UP0000-{ID}_00-MADEUPGAME000001'; BOOT = program(BOUGHT)
def games():                                                           # the texts of three games: made without an update, with 1.02, and one of the PlayStation Store
    text = (K / 'template/game.txt').read_text('utf8'); r = {}
    for n, t in (('disc', text), ('update', text + '\n[update]\nversion = 01.02\npackage = 01.02 1 0123456789abcdef0123456789abcdef01234567\n'), ('store', text.replace('/dev_bdvd/PS3_GAME/USRDIR', f'/dev_hdd0/game/{ID}/USRDIR', 1).replace('disc PS3_GAME/USRDIR', 'disc USRDIR', 1).replace('longest_name = 100', f'longest_name = 100\nsample = {len(BOOT)} USRDIR/EBOOT.BIN', 1))):
        g = T / 'games' / n; shutil.copytree(K / 'template', g); (g / 'game.txt').write_text(t, 'utf8'); game_file.make(g, g / 'made'); r[n] = g / 'made/game_text.cpp'
    return r
def cl(*a): r = subprocess.run([str(where.CLANG_CL), '-nologo', '-std:c++20', '-EHsc', '-O1', '-w', '-DNOMINMAX', '-DWIN32_LEAN_AND_MEAN', '-D_CRT_SECURE_NO_WARNINGS', *map(str, a)], capture_output=True, text=True, errors='replace'); return '' if not r.returncode else (r.stdout + r.stderr)[-1500:]
def build(t, src, own, texts):                                         # src: where sources.cpp and rpcs3_drive.h lie (a planted mistake is in a copy of them); own: what stays the same
    o = t / 'obj'; o.mkdir(parents=True, exist_ok=True); said = cl('-c', f'-I{K / "runtime/src"}', f'-I{K / "launcher/src"}', src / 'launcher/src/sources.cpp', src / 'tests/x/drive.cpp', f'-Fo{o}/')
    return said or ''.join(cl(o / 'sources.obj', o / 'drive.obj', *own, T / 'own' / f'{n}.obj', f'-Fe{t / n}.exe', '-link', 'shell32.lib', 'ole32.lib', 'user32.lib') for n in texts)
def source(t, change=None):
    for a, b in (('launcher/src/sources.cpp',) * 2, ('launcher/src/sources.h',) * 2, ('launcher/src/stand_in.h',) * 2, ('launcher/src/chd.h',) * 2, ('runtime/src/rpcs3_drive.h',) * 2, ('runtime/src/licence.h',) * 2, ('tests/rpcs3_drive/drive.cpp', 'tests/x/drive.cpp')):
        if not (K / a).is_file(): continue
        s = (K / a).read_text('utf8'); put(t / b, (s.replace(*change[1:]) if change and change[0] == a.split('/')[-1] else s).encode())
def places():                                                          # every folder that is asked about, once for all
    P = T / 'PC é'; rap = lambda d, name, n=16: put(d / 'home/00000001/exdata' / name, b'r' * n)
    a = P / 'RPCS3'; put(a / 'rpcs3.exe'); d = drive(a / 'dev_hdd0'); logo = {'PS3LOGO.DAT': b'l'}; has(d, ID, '01.02', **logo, **{'USRDIR/EBOOT.BIN': b'p'}); has(d, ID + '_DLC', **logo); has(d, 'WXYZ54321', '01.05', 'WXYZ54321', **logo); has(d, ID + 'DATA', **{'USRDIR/made.bin': b'm'}); has(d, 'BACKUP', kind='DG', **logo); rap(d, BOUGHT + '.rap'); rap(d, f'UP0000-{ID}_00-SHORT.rap', 15); rap(d, 'UP0000-WXYZ54321_00-X.rap'); (d / 'game/$locks').mkdir()
    b = P / 'elsewhere'; put(b / 'rpcs3.exe'); d = drive(P / 'my drive'); put(b / 'config/vfs.yml', f'$(EmulatorDir): ""\n/dev_hdd0/: {d.as_posix()}/\n/dev_flash/: $(EmulatorDir)dev_flash/\n'.encode()); drive(b / 'dev_hdd0'); has(d, 'PACK', **{'USRDIR/A.EDAT': b'NPD\0' + struct.pack('>III', 4, 3, 0) + BOUGHT.encode().ljust(48, b'\0') + bytes(200)})
    c = P / 'nothing'; put(c / 'rpcs3.exe'); drive(c / 'dev_hdd0'); has(c / 'dev_hdd0', 'WXYZ54321', '01.05', 'WXYZ54321', **logo); (P / 'port/game').mkdir(parents=True); has(P / 'only/dev_hdd0', ID, '01.01', **logo)
    e = P / 'store'; put(e / 'rpcs3.exe'); d = drive(e / 'dev_hdd0'); has(d, ID, kind='HG', **{'USRDIR/EBOOT.BIN': BOOT, 'USRDIR/DLC/a.bin': b'a'}); rap(d, BOUGHT + '.rap'); has(P / 'half', ID, kind='HG', **{'USRDIR/EBOOT.BIN': BOOT[:-1]}); has(P / 'of a disc', ID, '01.02', **{'USRDIR/EBOOT.BIN': BOOT}); has(P / 'other', 'WXYZ54321', title='WXYZ54321', kind='HG', **{'USRDIR/EBOOT.BIN': BOOT})
    put(P / 'free.self', program(BOUGHT, 3)); put(P / 'disc.self', program(BOUGHT, 2, b'none')); put(P / 'odd.self', program('../../x')); put(P / 'bought.self', BOOT); put(P / 'dlc/deep/a/b' / (BOUGHT + '.rap'), b'r' * 16); put(P / 'far/1/2/3/4/5' / (BOUGHT + '.rap'), b'r' * 16); return P
def ask(t, P):
    wrong = []; n = [0]; run = lambda g, *a: subprocess.run([str(t / f'{g}.exe'), *map(str, a)], capture_output=True, text=True, encoding='utf8', errors='replace', timeout=30, env=ENV).stdout.replace('\\', '/')
    def say(what, said, *words): n[0] += 1; wrong.extend(f'{what}: {w!r} was expected, said was: {said}' for w in words if (w.lstrip('!') in said) == (w[0] == '!'))
    d = P / 'RPCS3/dev_hdd0'; at = f'at: {d.as_posix()}|'
    for what, p in (('rpcs3.exe', P / 'RPCS3/rpcs3.exe'), ('its folder', P / 'RPCS3'), ('with a stroke at the end', f'{P / "RPCS3"}\\'), ('the folder itself', d), ('a folder in it', d / 'game'), ('the game in it', d / 'game' / ID), ('deeper', d / 'game' / ID / 'USRDIR'), ('a file in it', d / 'game' / ID / 'USRDIR/EBOOT.BIN')): say(what, run('update', 'drive', p), 'right', at)
    say('what is in it', run('update', 'drive', d), 'right at', 'it has update 1.02, one folder with DLC and one licence.', 'update 01.02 fits 1 content 1 licences 1 any 1'); say('a port without that update', run('disc', 'drive', d), 'right, but', 'from the game without an update: update 1.02 is not used', 'fits 0')
    say('RPCS3 keeps it elsewhere', run('disc', 'drive', P / 'elsewhere/rpcs3.exe'), 'right at', f'at: {(P / "my drive").as_posix()}|', 'content 1'); say('under another name', run('disc', 'drive', P / 'my drive/game/PACK'), f'at: {(P / "my drive").as_posix()}|'); say('nothing for this game', run('disc', 'drive', P / 'nothing'), 'right, but', 'Nothing is installed in it for this game', 'any 0'); say("a port's own folder", run('disc', 'drive', P / 'port'), 'wrong', 'was not found here'); say('a folder that is not there', run('disc', 'drive', P / 'gone'), 'wrong'); say('nothing chosen', run('disc', 'drive', ''), 'right at: |')
    o = P / 'only/dev_hdd0'; say('a copy without users, with an older update', run('update', 'drive', o / 'game' / ID), 'right, but', f'at: {o.as_posix()}|', 'update 01.01 fits 0')
    x = {n: P / n / 'rpcs3.exe' for n in ('RPCS3', 'elsewhere', 'nothing', 'store')}; say('the first with something', run('disc', 'find', x['nothing'], x['elsewhere'], x['RPCS3']), (P / 'my drive').as_posix() + '|'); say('one with the right update before it', run('update', 'find', x['nothing'], x['elsewhere'], x['RPCS3']), d.as_posix() + '|'); say('none', run('disc', 'find', x['nothing'], P / 'gone/rpcs3.exe'), '|', '!PC')
    s = P / 'store/dev_hdd0/game' / ID; here = f'at: {s.as_posix()}|'
    for what, p in (('the game', s), ('its program', s / 'USRDIR/EBOOT.BIN'), ('USRDIR', s / 'USRDIR'), ('the hard disk', P / 'store/dev_hdd0'), ('that RPCS3', P / 'store/rpcs3.exe')): say('store game, ' + what, run('store', 'disc', p), 'right at', here, 'installed.')
    say('store game in the drive', run('store', 'drive', P / 'store'), 'the game itself and one licence', 'game 1'); say('the same for a port of a disc', run('disc', 'drive', P / 'store'), 'game 0'); say('a port of a disc does not take it', run('disc', 'disc', s), 'wrong'); say('half of it', run('store', 'disc', P / 'half/game' / ID), 'wrong', 'another size'); say('an update is not the game', run('store', 'disc', P / 'of a disc/game' / ID), 'wrong', 'belongs to a disc'); say('another game', run('store', 'disc', P / 'other/game/WXYZ54321'), 'wrong', 'another game'); say('a folder without it', run('store', 'disc', P / 'port'), 'wrong', 'is not in this folder'); say('the one with it is found', run('store', 'find', x['RPCS3'], x['store']), (P / 'store/dev_hdd0').as_posix() + '|')
    rap = P / 'store/dev_hdd0/home/00000001/exdata' / (BOUGHT + '.rap'); say('a bought program', run('disc', 'licence', P / 'bought.self', P / 'store/dev_hdd0'), f'{BOUGHT}|{rap.as_posix()}|'); say('its licence below a folder', run('disc', 'licence', P / 'bought.self', P / 'dlc'), f'deep/a/b/{BOUGHT}.rap|'); say('not one that lies deeper than anybody puts it', run('disc', 'licence', P / 'bought.self', P / 'far'), f'{BOUGHT}||'); say('no licence there', run('disc', 'licence', P / 'bought.self', P / 'nothing/dev_hdd0'), f'{BOUGHT}||')
    for what in ('free', 'disc', 'odd'): r = run('disc', 'licence', P / f'{what}.self', P / 'dlc'); n[0] += 1; wrong.extend([] if r.strip() == '||' else [f'{what}: needs no licence: {r}'])
    return n[0], wrong
S, R = 'sources.cpp', 'rpcs3_drive.h'; MISTAKES = [(S, 'return is_dir(d) ? d : fs::path(); };', 'return exe.parent_path() / "dev_hdd0"; };'), (S, 'if (!_wcsicmp(q.filename().c_str(), L"dev_hdd0")) return q;', ''), (S, '&& is_dir(q / "home/00000001")) return q;', ') return q;'), (S, 'if (s["TITLE_ID"] != title_id() || s["CATEGORY"] == "DG") continue;', 'if (s["CATEGORY"] == "DG") continue;'), (S, 'if (s["TITLE_ID"] != title_id() || s["CATEGORY"] == "DG") continue;', 'if (s["TITLE_ID"] != title_id()) continue;'),
    (S, 'if (!rt::from_package(p)) continue;', ''), (S, '&& r.update == own.update_version;', ';'), (S, 'find(id) != std::string::npos) r.licences++', 'size()) r.licences++'), (S, 'i->file_size(w) == 16 && !w && utf8', '!w && utf8'), (S, 'if (d.fits || d.game) return d.at;', ''), (S, 'd.any()) { if (d.fits', 'true) { if (d.fits'), (S, 'r.game |= game_file().on_hard_disk() && is_file', 'r.game |= is_file'), (S, 'if (!rt::on_disk_whole(s["CATEGORY"])) {', 'if (false) {'), (S, 'if (size_of(r / fs::u8path(k.path)) != k.bytes) {', 'if (false) {'), (S, 'places.push_back(d / "game" / title_id());', ''), (S, 'if (v.empty()) { f.warning = true;', 'if (v.empty()) {'),
    (R, '&& category != "DG" && category != "GD"', '&& category != "DG"'), (R, '(number(b + 24, 4) != 1 && number(b + 24, 4) != 2)', 'false'), (R, 'memcmp(b + 16, "NPD", 4) ||', ''), (R, 'number(h + 0x58, 8)', 'number(h + 0x50, 8)'), (R, '? s : std::string(); } return {};', '? s : s; } return {};'), (R, 'if (right(i->path() / "exdata" / name))', 'if (false)'), (R, 'i.depth() > 2', 'i.depth() > 0')]
code = 1
try:
    texts = games(); own = T / 'own'; own.mkdir(); jobs = [('chd', K / 'launcher/src/chd.c'), ('libchdr', K / 'third_party/libchdr/all.c')]
    with ThreadPoolExecutor(4) as ex:
        c = ex.submit(lambda: [subprocess.run([str(where.CLANG_CL), '-nologo', '-c', '-O1', '-w', '-D_CRT_SECURE_NO_WARNINGS', f'-I{K / "third_party"}', f'-I{K / "launcher/src"}', str(f), f'-Fo{own / o}.obj'], check=True, capture_output=True) for o, f in jobs]); said = ''.join(ex.map(lambda x: cl('-c', f'-I{K / "runtime/src"}', x[1], f'-Fo{own / x[0]}.obj'), [*texts.items(), ('packages', K / 'launcher/src/packages.cpp'), ('game_file', K / 'runtime/src/game_file.cpp')])); c.result()
    same = [own / f'{n}.obj' for n in ('chd', 'libchdr', 'packages', 'game_file')]; t = T / 'right'; source(t); said += build(t, t, same, texts); P = places()
    if said: print('the test does not compile: ' + said)
    else:
        before = sorted((str(f), f.stat().st_mtime_ns) for f in P.rglob('*')); n, wrong = ask(t, P); wrong += [] if before == sorted((str(f), f.stat().st_mtime_ns) for f in P.rglob('*')) else ["something was written into the player's folders"]; print('\n'.join('WRONG: ' + w for w in wrong)); print(f'{n} questions, {len(wrong)} wrong' if wrong else f'all right: {n} questions'); code = bool(wrong)
        if '--mutate' in sys.argv and not wrong:
            def mistake(k):
                m = MISTAKES[k]; f = K / ('launcher/src' if m[0] == S else 'runtime/src') / m[0]; many = f.read_text('utf8').count(m[1])
                if many != 1: return k, f'text found {many} times'
                t = T / f'm{k}'; source(t, m); e = build(t, t, same, texts); return k, e[-300:] if e else '' if ask(t, P)[1] else 'not noticed'
            with ThreadPoolExecutor(int(os.environ.get('TMX_JOBS') or 4)) as ex: res = list(ex.map(mistake, range(len(MISTAKES))))
            for k, why in res: why and print('NOT GOOD', MISTAKES[k][0], MISTAKES[k][1][:80], '|', why)
            print(sum(not w for _, w in res), 'of', len(res), 'mistakes noticed'); code = any(w for _, w in res)
finally: shutil.rmtree(T, ignore_errors=True)
sys.exit(code)
