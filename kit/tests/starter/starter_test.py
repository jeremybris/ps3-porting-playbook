"""PROGRAM.exe for a port on this PC (tools/make_exe.py, launcher/starter): python ../kit/tests/starter/starter_test.py        needs no game, Windows only, about 30 seconds
A made-up game in a folder with a blank and an accent gets its program; stand_in.cpp stands in for tmx.exe and writes down how it was started. No window is opened. For a moment there is an empty folder "Made Up & Co" in Saved Games."""
import ctypes, os, shutil, struct, subprocess, sys, tempfile, time, uuid
from pathlib import Path
K = Path(__file__).resolve().parents[2]; bad = 0; T = Path(tempfile.mkdtemp(prefix='starter_')); G = T / 'My gamé'; NAME = 'Made Up & Co.exe'
def say(ok, what, more=''): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what, '' if ok else more, flush=True)
clean = {k: v for k, v in os.environ.items() if not k.upper().startswith('TMX_')} | {'PORT_GAME': str(G), 'TMX_NO_BOX': '1', 'PYTHONIOENCODING': 'utf8'}
class Known(ctypes.Structure): _fields_ = [('b', ctypes.c_ubyte * 16)]
def saved_games(): p = ctypes.c_wchar_p(); ctypes.windll.shell32.SHGetKnownFolderPath(ctypes.byref(Known((ctypes.c_ubyte * 16)(*uuid.UUID('4C5C32FF-BB9D-43b0-B5B4-2D72E54EAAA4').bytes_le))), 0x4000, None, ctypes.byref(p)); return Path(p.value)      # asked from Windows a second way
SAVES = saved_games() / 'Made Up & Co'; ours = not SAVES.exists()
def make(): r = subprocess.run([sys.executable, '-B', K / 'tools/make_exe.py'], env=clean, cwd=T, capture_output=True, text=True, encoding='utf8', errors='replace'); return r.returncode, r.stdout + r.stderr
def start(folder, *a, **more):                                         # from another folder than the game's, as a link on the desktop may do
    f = folder / 'started.txt'; f.unlink(missing_ok=True); r = subprocess.run([folder / NAME, *a], env=clean | more, cwd=T, timeout=30).returncode; end = time.time() + 15
    while r == 0 and not f.exists() and time.time() < end: time.sleep(.05)
    return r, [tuple(l.split('=', 1)) for l in f.read_text('utf8').splitlines()] if f.exists() else []
try:
    shutil.copytree(K / 'template', G); t = (G / 'game.txt').read_text('utf8'); t = t.replace('title = Empty Game', 'title = Made Up: "gamé™" \\new').replace('program = Empty Game ', 'program = Made Up & Co ').replace('version = 0.0.1', 'version = 1.2.3') + '\n[start]\nset = TMX_MADE_UP 12\nset = TMX_SIGNS a.B-c_1\n'; (G / 'game.txt').write_text(t, 'utf8')
    code, said = make(); say(code == 0 and (G / NAME).exists(), 'the program is made', said)
    if bad: sys.exit(1)
    say('without an icon' in said and 'not built yet' in said, 'a missing icon and a missing game are said', said)
    r = subprocess.run([sys.executable, '-B', '-c', 'import run; print(run.EXE)'], env=clean | {'PYTHONPATH': str(K / 'tests/system')}, cwd=T, capture_output=True, text=True, encoding='utf8', errors='replace'); say(r.stdout.strip() == NAME and "'system.exe'" not in (K / 'tests/system/run.py').read_text('utf8'), 'the program of the system tests is called like the game', r.stdout + r.stderr[-400:])
    r, _ = start(G); say(r == 1, 'without the game it ends with an error', r)
    sys.path.insert(0, str(K / 'tools')); os.environ['PORT_GAME'] = str(G); import where
    e = clean | dict(l.split('=', 1) for l in subprocess.run(f'"{where.VCVARS}" >nul && set', shell=True, capture_output=True, text=True).stdout.splitlines() if '=' in l); (G / 'build/runtime').mkdir(parents=True)
    subprocess.run([where.CLANG_CL, '-nologo', '-std:c++20', '-O1', '-MT', '-w', '-D_CRT_SECURE_NO_WARNINGS', K / 'tests/starter/stand_in.cpp', f'-Fo{T / "stand_in.obj"}', f'-Fe{G / "build/runtime/tmx.exe"}', '-link', 'user32.lib'], check=True, env=e)
    r, x = start(G, 'one', 'two words'); d = dict(x); say(r == 0 and x, 'it starts the game', (r, x)); say(d.get('folder') == str(G), "in the port's folder", x); say((d.get('TMX_USER'), d.get('TMX_LOG')) == ('user', 'build\\run\\log.txt') and (G / 'build/run').is_dir(), 'settings and log have their places', x); say(Path(d.get('TMX_SAVES', '')) == SAVES and SAVES.is_dir(), "saved games go to a folder with the game's name in Windows' own Saved Games, and it is made", x); say(d.get('TMX_CONTENT') == str(G / 'updates or DLC'), 'updates and DLC are looked for beside the program', x)
    say([v for k, v in x if k == 'argument'] == ['one', 'two words'], 'arguments are passed on', x); say(d.get('window') == 'no', 'no black window beside the game', x)
    say(d.get('program') == NAME, "it runs under the game's own name", x); O = G / 'build/runtime'; b = (O / 'tmx.exe').read_bytes(); (O / 'tmx.exe').unlink(); (O / 'tmx.exe').write_bytes(b + b'new'); _, x = start(G); say(dict(x).get('program') == NAME and (O / NAME).read_bytes().endswith(b'new'), 'after a new build the name stands for the new one', x)
    with open(O / NAME, 'rb'): _, x = start(G)
    say(dict(x).get('program') in (NAME, 'tmx.exe'), 'a name that is in use does not keep the game from starting', x)
    r = subprocess.run([G / NAME, 'fail'], env=clean, cwd=T, timeout=30).returncode; say(r == 1, 'a game that ends at once is not passed over', r)
    at = time.time(); r = subprocess.run([G / NAME, 'stay'], env=clean, cwd=T, timeout=30).returncode; at = time.time() - at; say(r == 0 and at < 8.5, 'a game that goes on is left to itself', (r, at)); time.sleep(max(0, 10 - at))
    _, x = start(G, TMX_USER='elsewhere'); say(dict(x).get('TMX_USER') == 'elsewhere', 'what is already set stays', x); say(not dict(x).get('TMX_SAVES') and not dict(x).get('TMX_CONTENT'), "who names a folder for the user does not touch the player's saves", x); _, x = start(G, TMX_SAVES='mine'); say(dict(x).get('TMX_SAVES') == 'mine', 'another folder for the saves can be named', x)
    say((d.get('TMX_MADE_UP'), d.get('TMX_SIGNS')) == ('12', 'a.B-c_1'), 'what [start] sets goes with it', d); _, x = start(G, TMX_MADE_UP='0'); say(dict(x).get('TMX_MADE_UP') == '0' and dict(x).get('TMX_SIGNS'), 'what is set already wins over [start]', x)
    L = G / 'build/run/log.txt'; E = G / 'build/run/earlier'; say(not E.exists(), 'without a log there are no earlier ones')
    for i in range(23): L.write_text(f'log {i}'); os.utime(L, (1.7e9 + i, 1.7e9 + i)); i in (0, 21, 22) and start(G) or L.exists() and L.replace((E / time.strftime('log_%Y%m%d_%H%M%S.txt', time.localtime(1.7e9 + i))))
    e = sorted(E.iterdir()); say(len(e) == 20 and [q.read_text() for q in e] == [f'log {i}' for i in range(3, 23)] and not L.exists(), 'the logs of the last 20 starts stay', e); (E / 'mine.txt').write_text('mine'); L.write_text('held')
    with open(L): r, x = start(G); say(r == 0 and x and L.read_text() == 'held', 'a log in use does not keep the game from starting', (r, x))
    start(G, TMX_LOG='elsewhere.txt'); say(L.read_text() == 'held' and (E / 'mine.txt').exists(), 'who names a log keeps the others as they are')
    p = (G / NAME).read_bytes(); at = struct.unpack_from('<I', p, 60)[0]; say(struct.unpack_from('<H', p, at + 24 + 68)[0] == 2, 'a program with windows, not a console program')
    say(p.count('Made Up: "gamé™" \\new'.encode('utf-16le')) >= 2 and '1.2.3'.encode('utf-16le') in p, 'title and version of game.txt are in it')
    icon = bytes(4 * 16 * 16); i = struct.pack('<IiiHHIIiiII', 40, 16, 32, 1, 32, 0, len(icon), 0, 0, 0, 0) + icon + bytes(64); (G / 'launcher/icon').mkdir(parents=True); (G / 'launcher/icon/game.ico').write_bytes(struct.pack('<HHHBBBBHHII', 0, 1, 1, 16, 16, 0, 0, 1, 32, len(i), 22) + i)
    code, said = make(); say(code == 0 and 'without an icon' not in said and len((G / NAME).read_bytes()) > len(p), 'made again, now with the icon', said)
    before = (G / NAME).read_bytes()
    with open(G / NAME, 'rb'): code, said = make()
    say(code != 0 and 'could not be replaced' in said and (G / NAME).read_bytes() == before, 'one that is in use is left alone, and that is said', said)
    (G / NAME).rename(T / 'ours.exe'); (G / NAME).write_bytes(b'MZ of somebody else'); code, said = make(); say(code != 0 and 'left alone' in said and (G / NAME).read_bytes() == b'MZ of somebody else', 'a program that it did not make is left alone', said); (T / 'ours.exe').replace(G / NAME)
    # two versions: which program is started
    s = (G / 'game.txt').read_text('utf8'); main = s[s.index('[program main]'):s.index('[system]')].replace('exe/game/', 'exe/update/').replace('generated/ppu', 'generated/ppu_update').replace('from = disc PS3_GAME/', 'from = update '); (G / 'game_update.txt').write_text(main + '\n[update]\nversion = 01.10\nmust_have = 5 USRDIR/EBOOT.BIN\nmust_have = 3 USRDIR/more/a.dat\n', 'utf8')
    code, said = make(); say(code == 0, 'made for two versions', said); U = G / 'build/runtime_update'; O = G / 'build/runtime'
    def which(**more): r, x = start(G, **more); return 'update' if Path(dict(x).get('path', '')).parent == U else 'disc' if Path(dict(x).get('path', '')).parent == O else (r, x)
    def put(at, *left_out, size=5): [(f.parent.mkdir(parents=True, exist_ok=True), f.write_bytes(bytes(n))) for f, n in ((at / 'USRDIR/EBOOT.BIN', size), (at / 'USRDIR/more/a.dat', 3)) if f.name not in left_out]
    put(G / 'game/update'); say(which() == 'disc', 'the program with the update is not built: the other one', which()); U.mkdir(); shutil.copy(O / 'tmx.exe', U / 'tmx.exe'); say(which() == 'update', 'the update is in the game', which()); say(which(TMX_GAME_VERSION='disc') == 'disc', 'somebody wants the disc alone')
    shutil.rmtree(G / 'game/update'); say(which() == 'disc', 'no update', which()); say(which(TMX_GAME_VERSION='update') == 'update', 'somebody wants the update'); C = G / 'updates or DLC/a b/BLUS00000'; put(C); say(which() == 'update', 'the update waits among the packages', which())
    shutil.rmtree(C.parent); put(C, 'a.dat'); say(which() == 'disc', 'half an update is none', which()); put(C, size=6); say(which() == 'disc', 'another update is none', which()); shutil.rmtree(C.parent)
    M = T / 'moved'; G.rename(M); r, x = start(M); say(r == 0 and dict(x).get('folder') == str(M), 'the whole folder can be moved', (r, x))
finally:
    shutil.rmtree(T, ignore_errors=True)
    if ours and SAVES.is_dir(): SAVES.rmdir()                            # only an empty one can go
print(f'{bad} wrong' if bad else 'right'); sys.exit(bad != 0)
