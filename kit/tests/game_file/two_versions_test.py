"""A game that is made with its update when the player has it, and as it is on the disc when not (game_update.txt): python ../kit/tests/game_file/two_versions_test.py [--mutate]
A made-up game, no real files. What game_file.py makes of the two texts and refuses; which version the program goes by; what the setup says of an update, a package and decrypted files. --mutate plants mistakes: every one has to be noticed."""
import hashlib, struct, subprocess, sys, tempfile
from pathlib import Path
H = Path(__file__).resolve().parent; K = H.parents[1]; sys.path.insert(0, str(K / 'tools')); import game_file as G, where
sys.stdout.reconfigure(encoding='utf-8'); cases = failed = 0
def right(ok, what):
    global cases, failed; cases += 1
    if not ok: failed += 1; print('WRONG:', what)
good = (H / 'good.txt').read_text('utf8'); ID = 'ABCD12345'; sha = lambda b: hashlib.sha1(b).hexdigest(); DISC, UPDATE, SEA, LIB, SAILS = b'\x7fELF disc', b'\x7fELF update', b'\x7fELF sea', b'\x7fELF lib' + bytes(900), b'sails'
for old, new in (('0123456789abcdef0123456789abcdef01234567', sha(DISC)), ('1123456789abcdef0123456789abcdef01234567', sha(SEA)), ('3123456789abcdef0123456789abcdef01234567', sha(SAILS))): good = good.replace(old, new)
good = good.replace('[library libboat]\nfile = exe/system/libboat.prx\nsha1 = 2123456789abcdef0123456789abcdef01234567\nbytes = 1000\nfrom = system sys/external/libboat.sprx\nplace = 2000000\nimports_from = 1000\n', '')
def program(name, file, s, frm, code, more=''): return f'[program {name}]\nstart = /dev_hdd0/game/{ID}/USRDIR/{file}\nfile = exe/update/{file}\nsha1 = {s}\nbytes = 99\nfrom = {frm}\ncode = generated/{code}\nspu = exe/update/{code}\n{more}\n'
over = '; the update\n' + program('harbour', 'EBOOT.elf', sha(UPDATE), 'update USRDIR/EBOOT.BIN', 'ppu_update') + program('open_sea', 'sea.elf', sha(SEA), 'disc PS3_GAME/USRDIR/sea.self', 'ppu_open_sea_update', 'hooks = hooks_new.txt') + '[update]\nversion = 01.01\nmust_have = 11 USRDIR/EBOOT.BIN\n'
def refused(o, words, b=good):
    with tempfile.TemporaryDirectory() as t:
        (Path(t) / 'game.txt').write_text(b, 'utf8'); (Path(t) / 'game_update.txt').write_text(o, 'utf8')
        try: G.both(t); said = 'nothing'
        except G.Wrong as e: said = str(e)
        right(words in said, f'"{words}" was expected, said was: {said}')
refused('x = 1\n' + over, 'something stands before'); refused(over + '[update]\nversion = 01.02\n', '[update] stands there twice'); refused(over + '[program sea]\n', '[program sea] is not in game.txt'); refused(over.split('[update]')[0], '[update] has to stand there'); refused(over, 'and not in game.txt', good + '[update]\nversion = 01.01\n')
refused(over.replace('ppu_update', 'ppu'), 'is the same as in game.txt'); refused(over.replace('exe/update/sea.elf', 'exe/game/sea.elf'), 'file of [program open_sea] is the same'); refused(over.replace('hooks_new.txt', 'other/hooks_sea.txt'), 'every list needs a name of its own'); refused(over + good[good.index('[disc]'):good.index('[pictures]')].replace('= 60', '= 61'), 'longest_name in [disc] has to be the same')
def package(kind, version, needs, title=ID, cut=0):
    m = b''.join(struct.pack('>II', w, len(d)) + d for w, d in ((3, struct.pack('>I', kind)), (8, bytes(6) + bytes.fromhex(version)), *([(11, bytes.fromhex(needs) + bytes(2))] if needs else []))); n = 3 if needs else 2; size = 0x1000
    h = b'\x7fPKG' + struct.pack('>HHIIIIQ', 0x8000, 1, 0x100, n, 0x80, 0, size) ; h = h.ljust(0x30, b'\0') + f'UP0000-{title}_00-PAPERBOATS000000'.encode(); return (h.ljust(0x100, b'\0') + m).ljust(size, b'\0')[:size - cut]
def sfo(version, title=ID):
    k = [('APP_VER', version), ('CATEGORY', 'GD'), ('TITLE_ID', title)]; keys = b''.join(a.encode() + b'\0' for a, _ in k).ljust(28, b'\0'); table = data = b''; at = 0
    for a, v in k: b = v.encode() + b'\0'; b4 = b.ljust(-(-len(b) // 4) * 4, b'\0'); table += struct.pack('<HHIII', at, 0x204, len(b), len(b4), len(data)); data += b4; at += len(a) + 1
    return b'\0PSF' + struct.pack('<IIII', 0x101, 20 + len(table), 20 + len(table) + len(keys), 3) + table + keys + data
def put(p, b): p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(b)
def build(t, L):
    for o, f in (('chd', K / 'launcher/src/chd.c'), ('libchdr', K / 'third_party/libchdr/all.c')):                # sources.cpp reads packed images with them
        c = subprocess.run([str(where.CLANG_CL), '-nologo', '-c', '-O1', '-w', '-D_CRT_SECURE_NO_WARNINGS', f'-I{K / "third_party"}', f'-I{K / "launcher/src"}', str(f), f'-Fo{t / o}.obj'], capture_output=True, text=True, errors='replace')
        if c.returncode: return False, (c.stdout + c.stderr)[-1500:]
    r = subprocess.run([str(where.CLANG_CL), '-nologo', '-std:c++20', '-EHsc', '-O1', '-DNOMINMAX', '-DWIN32_LEAN_AND_MEAN', '-D_CRT_SECURE_NO_WARNINGS', '-w', f'-I{K / "runtime/src"}', f'-I{K / "launcher/src"}', str(H / 'two_versions.cpp'), str(L / 'sources.cpp'), str(L / 'packages.cpp'), str(L / 'game_file.cpp'), str(t / 'made/game_text.cpp'), str(t / 'chd.obj'), str(t / 'libchdr.obj'), f'-Fe{t / "two.exe"}', f'-Fo{t}/', '-link', 'shell32.lib', 'ole32.lib', 'user32.lib'], capture_output=True, text=True, errors='replace')
    return r.returncode == 0, (r.stdout + r.stderr)[-1500:]
WANT = {}                                                              # name: (words the program has to say, or a "!" before them: must not)
def ask(t):
    run = lambda *a, env={}: subprocess.run([str(t / 'two.exe'), *map(str, a)], capture_output=True, text=True, encoding='utf8', errors='replace', timeout=60, env={**{k: v for k, v in __import__('os').environ.items() if not k.startswith(('TMX_', 'PORT_'))}, **env}).stdout; wrong = []
    def say(what, said, *words): wrong.extend(f'{what}: {w!r} was expected, said was: {said}' for w in words if (w.lstrip('!') in said) == (w[0] == '!'))
    say('no word', run('version'), 'disc', 'exe/game/EBOOT.elf', 'said update: update exe/update/EBOOT.elf 01.01', 'said disc: disc exe/game/EBOOT.elf'); say('the variable', run('version', env={'TMX_GAME_VERSION': 'update'}), 'first: update'); say('another word', run('version', env={'TMX_GAME_VERSION': 'x'}), 'first: disc')
    say('no update', run('update', ''), 'right', 'at: |'); say('the folder', run('update', t / 'right'), 'right', 'Version 1.01, installed'); say('above it', run('update', t / 'above'), 'right', ID); say('an old one', run('update', t / 'old'), 'wrong', 'version 1.00', 'can be made with 1.01', 'its package (.pkg)', '!no packages'); say('half of it', run('update', t / 'half'), 'wrong', 'not complete')
    say('its package', run('update', t / 'pkg'), 'right', 'packages 1', 'in its package'); say('on top of 1.00', run('update', t / 'pkg100'), 'right', 'packages 1'); say('DLC of that version', run('update', t / 'dlc'), 'wrong', 'not the update'); say('on top of another update', run('update', t / 'pkg_needs'), 'wrong', 'not the update'); say('half a package', run('update', t / 'pkg_cut'), 'wrong', 'not complete'); say('another version', run('update', t / 'pkg_102'), 'wrong', 'not the update')
    say('files of the disc', run('plain', t / 'plain_disc'), 'right', 'files 3 disc'); say('files of the update', run('plain', t / 'plain_update'), 'right', 'files 3 update'); say('neither', run('plain', t / 'plain_none'), 'wrong')
    return wrong
with tempfile.TemporaryDirectory(prefix='tmx_two_') as t:
    t = Path(t); (t / 'game.txt').write_text(good, 'utf8'); (t / 'game_update.txt').write_text(over, 'utf8')
    for n in ('hooks_sea.txt', 'patches_sea.txt', 'hooks_new.txt'): (t / n).write_text('; none\n')
    (t / 'states_sea.inc').write_text('constexpr u32 kStates[1][44] = {};\n'); d, u = G.both(t); right(u.update.version == '01.01' and u.game.title == d.game.title and [x.file for x in u.programs] == ['exe/update/EBOOT.elf', 'exe/update/sea.elf'], 'the text with the update'); G.make(t, t / 'made')
    a, b = ((t / 'made' / n).read_text('utf8') for n in ('prepare.txt', 'prepare_update.txt')); right('exe/update' not in a and 'exe/game/EBOOT.elf' not in b and 'exe/update/EBOOT.elf generated/ppu_update' in b and 'hooks_new.txt' in b and 'hooks_new.txt' not in a, 'a recipe for each')
    alone = t / 'alone'; alone.mkdir(); [(alone / n).write_bytes((t / n).read_bytes()) for n in ('game.txt', 'hooks_sea.txt', 'patches_sea.txt', 'states_sea.inc')]; G.make(alone, alone / 'made'); right(all((alone / 'made' / n).read_bytes() == (t / 'made' / n).read_bytes() for n in ('prepare.txt', 'parts.inc', 'spu_natives.inc', 'pictures.inc', 'launcher_names.h')), 'the version of the disc is made as it is without game_update.txt'); right(not (alone / 'made/prepare_update.txt').exists() and 'kGameTextUpdate = nullptr' in (alone / 'made/game_text.cpp').read_text(), 'a game of one version')
    boot = b'SCE\0 update'; put(t / 'right/PARAM.SFO', sfo('01.01')); put(t / 'right/USRDIR/EBOOT.BIN', boot); put(t / 'above' / ID / 'PARAM.SFO', sfo('01.01')); put(t / 'above' / ID / 'USRDIR/EBOOT.BIN', boot); put(t / 'old/PARAM.SFO', sfo('01.00')); put(t / 'old/USRDIR/EBOOT.BIN', boot); put(t / 'half/PARAM.SFO', sfo('01.01')); put(t / 'half/USRDIR/EBOOT.BIN', boot[:-1])
    for n, p in (('pkg', package(0x1E, '0101', '')), ('pkg100', package(0x1E, '0101', '0100')), ('dlc', package(0x0E, '0101', '')), ('pkg_needs', package(0x1E, '0101', '0109')), ('pkg_cut', package(0x1E, '0101', '', cut=9)), ('pkg_102', package(0x1E, '0102', ''))): put(t / n / 'a.pkg', p)
    for n, x in (('plain_disc', DISC), ('plain_update', UPDATE), ('plain_none', b'else')): put(t / n / 'EBOOT.elf', x); put(t / n / 'sea.elf', SEA); put(t / n / 'sails.sdat.unedat', SAILS)
    src = t / 'src'; src.mkdir(); S = {'sources.cpp': K / 'launcher/src/sources.cpp', 'packages.cpp': K / 'launcher/src/packages.cpp', 'game_file.cpp': K / 'runtime/src/game_file.cpp'}; [(src / n).write_bytes(p.read_bytes()) for n, p in S.items()]
    ok, said = build(t, src); right(ok, 'the test does not compile: ' + said)
    if ok: w = ask(t); cases += 30; failed += len(w); [print('WRONG:', x) for x in w]
    if ok and not w and '--mutate' in sys.argv:
        noticed = 0; M = [('sources.cpp', 'f.ok = optional_update(); return f; }', 'return f; }'), ('sources.cpp', 'if (p.empty()) { f.ok = optional_update(); return f; }', 'if (p.empty() || game_file().update_version.empty()) { f.ok = true; return f; }'), ('sources.cpp', 'u.update = true;', ''), ('sources.cpp', 'if (f2.ok || !optional_update()) return f2;', 'return f2;'), ('sources.cpp', 'for (auto& x : own.update_must_have)', 'for (auto& x : game_file().update_must_have)'),
            ('packages.cpp', '(k.patch && (k.needs', '((k.needs'), ('packages.cpp', '|| k.needs == "01.00"', ''), ('packages.cpp', '(k.needs.empty() || k.needs == "01.00")', 'true'), ('packages.cpp', 'if (!known) want.push_back', 'if (false) want.push_back'), ('packages.cpp', '& 0x10', '& 0x02'), ('game_file.cpp', '!strcmp(e, "update")', 'true'), ('game_file.cpp', 'updated() = update && can_update()', 'updated() = false'), ('game_file.cpp', 'return version_of(updated()); }', 'return version_of(false); }')]
        for f, x, y in M:
            text = S[f].read_text('utf8'); assert text.count(x) == 1, (f, x, text.count(x)); (src / f).write_text(text.replace(x, y), 'utf8'); ok, _ = build(t, src); seen = not ok or bool(ask(t)); noticed += ok and seen; (src / f).write_bytes(S[f].read_bytes())
            if not ok or not seen: print('NOT NOTICED:' if ok else 'DOES NOT COMPILE:', f, x, '->', y)
        print(f'{noticed} of {len(M)} planted mistakes noticed'); failed += noticed != len(M)
print(f'{cases} checks, {failed} wrong' if failed else f'all right: {cases} checks'); sys.exit(failed != 0)
