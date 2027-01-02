"""tools/disk.py removes from old test runs what can be made again, and nothing else. Needs no game: python tests/disk_test.py [--mutate]"""
import importlib.util, os, random, shutil, struct, subprocess, sys, tempfile, time, zlib
from pathlib import Path
KIT = Path(__file__).resolve().parents[1]; DISK = Path(os.environ.get('DISK_PY') or KIT / 'tools/disk.py'); failed = 0
def need(right, what):
    global failed; failed += not right; print('right' if right else 'WRONG', what)
def picture(w=321, h=200, level=0):                                     # as surfaces.cpp writes it: no filter, blocks that are only stored
    r = random.Random(5); rows = b''.join(b'\0' + bytes(c for x in range(w) for c in ((x + y) & 255, (y * 3 + r.randrange(3)) & 255, (255 - x) & 255)) for y in range(h)); c = zlib.compressobj(level); z = c.compress(rows) + c.flush()
    chunk = lambda n, b: struct.pack('>I', len(b)) + n + b + struct.pack('>I', zlib.crc32(n + b)); return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', z) + chunk(b'IEND', b'')
def points(d):                                                          # a small reader of its own: filters 0, 1 and 2
    w, h = struct.unpack('>II', d[16:24]); at = 8; z = b''
    while at < len(d):
        n, name = struct.unpack('>I4s', d[at:at + 8]); body = d[at + 8:at + 8 + n]; assert struct.unpack('>I', d[at + 8 + n:at + 12 + n])[0] == zlib.crc32(name + body); z += body if name == b'IDAT' else b''; at += 12 + n
    raw = zlib.decompress(z); row = w * 3; last = bytes(row); out = []
    for y in range(h):
        f = raw[y * (row + 1)]; r = bytearray(raw[y * (row + 1) + 1:(y + 1) * (row + 1)]); assert f < 3
        for i in range(row): r[i] = r[i] + (r[i - 3] if f == 1 and i > 2 else last[i] if f == 2 else 0) & 255
        last = bytes(r); out.append(last)
    return w, h, b''.join(out)
OLD = time.time() - 9 * 3600
def put(p, data=b'x', old=OLD): p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(data); os.utime(p, (old, old)); return p
def birthday(p, t):                                                     # Windows: when a folder was made
    import ctypes; from ctypes import wintypes as w; k = ctypes.WinDLL('kernel32'); k.CreateFileW.restype = w.HANDLE; k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]; h = k.CreateFileW(str(p), 0x100, 7, None, 3, 0x02200000, None); n = int((t + 11644473600) * 1e7); f = w.FILETIME(n & 0xFFFFFFFF, n >> 32)
    k.SetFileTime.argtypes = [w.HANDLE] + [ctypes.POINTER(w.FILETIME)] * 3; k.SetFileTime(h, ctypes.byref(f), ctypes.byref(f), ctypes.byref(f)); k.CloseHandle.argtypes = [w.HANDLE]; k.CloseHandle(h)
def age(folder, t=OLD):
    for d, _, _ in os.walk(folder, topdown=False): birthday(d, t) if os.name == 'nt' else os.utime(d, (t, t))
def run(port, name, t=OLD):
    r = port / 'build/runs' / name
    for f, d in (('log.txt', b'log'), ('run.sh', b'sh'), ('shot.png', picture()), ('sound.f32', bytes(300000)), ('store/pipelines', bytes(200000)), ('store/learned', b'l'), ('user/settings.ini', b's'), ('user/dev_hdd1/cache/c.dat', bytes(400000)), ('user/dev_hdd0/home/00000001/savedata/S/SAVE', b'save'),
                 ('user/dev_hdd0/game/ABCD12345/USRDIR/big.pak', bytes(9 << 20)), ('user/dev_hdd0/game/ABCD12345/USRDIR/state.dat', b'p'), ('user/dev_hdd0/game/ABCD12345/USRDIR/SAVEGAME.BIN', bytes(9 << 20)), ('saves/savedata/S/SAVE', bytes(90000)), ('saves/savedata/S/PIC1.PNG', picture()), ('long.log', bytes(9 << 20)), ('user/dev_hdd0/home/00000001/savedata/S/PIC1.PNG', picture()), ('pid', b'1')): put(r / f, d, t)
    age(r, t); return r
STAY = {'log.txt', 'run.sh', 'long.log', 'pid', 'store/learned', 'saves/savedata/S/SAVE', 'saves/savedata/S/PIC1.PNG', 'user/settings.ini', 'user/dev_hdd0/home/00000001/savedata/S/SAVE', 'user/dev_hdd0/home/00000001/savedata/S/PIC1.PNG', 'user/dev_hdd0/game_small_files/ABCD12345/USRDIR/state.dat', 'user/dev_hdd0/game_small_files/ABCD12345/USRDIR/SAVEGAME.BIN'}
def files(d): return {p.relative_to(d).as_posix(): p.read_bytes() for p in d.rglob('*') if p.is_file()}
def test():
    linux = os.name != 'nt'; spec = importlib.util.spec_from_file_location('disk', DISK); disk = importlib.util.module_from_spec(spec); spec.loader.exec_module(disk)
    if linux: real = disk.newest; disk.newest = lambda p: max([os.lstat(p).st_mtime] + [s.st_mtime for _, s, _ in disk.inside(p)])      # Linux: ctime cannot be set back, so the age is taken from mtime here
    with tempfile.TemporaryDirectory() as t:
        t = Path(t); port = t / 'port'; put(port / 'game.txt', b'title_id = ABCD12345'); far = t / 'far'; put(far / 'dev_hdd1/precious', b'precious'); base = put(port / 'build/base/big.pak', bytes(9 << 20)); (port / 'build/runs').mkdir(parents=True)
        put(port / 'tools/go.sh', b'X=build/runs/named/user\n'); R = {n: run(port, n) for n in ('plain', 'named', 'kept', 'hung', 'linked', 'stopped', 'over', 'listed', 'deep')}; fresh = run(port, 'fresh', time.time() - 60)
        put(R['stopped'] / 'log.txt', b'1.0 STOPPED: bad address\n'); put(R['over'] / 'log.txt', b'9.0 STOPPED: 60 seconds are over\n'); put(R['plain'] / 'odd.png', b'\x89PNG\r\n\x1a\n' + struct.pack('>I4sIIBBBBBI', 13, b'IHDR', 9, 9, 8, 2, 0, 0, 0, 0) + struct.pack('>I4sI', 0, b'IDAT', 0) + struct.pack('>I4s', 70000, b'IEND') + bytes(70004)); age(R['stopped']); age(R['over']); age(R['plain']); put(port / 'build/runs/up.py', b'for n in ("listed",): pass'); put(port / 'tools/plans/p.txt', b'runs/deep')
        put(R['kept'] / 'keep.txt'); put(R['hung'] / 'hang.txt'); age(R['kept']); age(R['hung'])
        (subprocess.run(['cmd', '/c', 'mklink', '/J', str(R['linked'] / 'user2'), str(far)], capture_output=True) if not linux else os.symlink(far, R['linked'] / 'user2')); os.link(base, R['linked'] / 'user/dev_hdd0/game/ABCD12345/USRDIR/base.pak'); (birthday(R['linked'] / 'user2', OLD) if not linux else os.utime(R['linked'] / 'user2', (OLD, OLD), follow_symlinks=False)); age(R['linked']); need((R['linked'] / 'user2/dev_hdd1/precious').is_file(), '(the link for the test is there)')
        copied = run(port, 'copied'); (birthday(copied / 'user', time.time()), os.utime(copied / 'user', (OLD, OLD))) if not linux else os.utime(copied / 'user')      # old files that were copied a moment ago
        for m, old in (('m7', OLD), ('m_input3', OLD), ('m8', time.time()), ('mine', OLD)): put(port / 'build/tests/system' / m / 't.exe', bytes(1000), old); age(port / 'build/tests/system' / m, old)
        before = {n: files(p) for n, p in {**R, 'fresh': fresh, 'copied': copied}.items()}; free, whole = disk.clean(port, say=lambda *a, **k: None); after = {n: files(port / 'build/runs' / n) for n in before}; same = lambda n: {k: v for k, v in after[n].items() if k != 'shot.png'} == {k: v for k, v in before[n].items() if k != 'shot.png'}
        need(set(after['plain']) == STAY | {'shot.png', 'odd.png', 'sound.f32'}, 'an old run loses what a start makes again, and only that')
        need(same('named'), 'a run that a script names stays'); need(same('kept'), 'a run with keep.txt stays'); need(same('hung'), 'a run that left a hang stays'); need(same('stopped') and not same('over'), 'a run that stopped with a fault stays, one whose time was over does not'); need(same('listed') and same('deep'), 'names in a script among the runs and in a folder below tools count'); pic = 'user/dev_hdd0/home/00000001/savedata/S/PIC1.PNG'; need(all(after['plain'][k] == before['plain'][k] for k in (pic, 'saves/savedata/S/PIC1.PNG')), 'the pictures of saves are not touched'); need(not list((port / 'build/runs').rglob('*.new')), 'no half written picture is left'); need(after['fresh'] == before['fresh'], 'a run of a moment ago is not touched at all'); need(after['copied'] == before['copied'], 'a run whose folders were made a moment ago from old files is not touched')
        need((far / 'dev_hdd1/precious').is_file() and base.stat().st_size == 9 << 20, 'nothing behind a link, and no other name of a file, is lost'); need('user/dev_hdd1/cache/c.dat' not in after['linked'], 'while the run with the link is cleared'); want = sum(len(v) for n in before for v in before[n].values()) - sum(len(v) for n in after for v in after[n].values()) - (9 << 20) + 2000; need(abs(free - want) < 5000, 'what it says it freed is what became free')
        left = {p.name for p in (port / 'build/tests/system').iterdir()}; need(left == {'m8', 'mine'}, 'folders of old planted mistakes go, others stay')
        small = after['plain']['shot.png']; need(len(small) < 0.6 * len(before['plain']['shot.png']) and points(small) == points(before['plain']['shot.png']), 'a picture becomes smaller and keeps every point'); need(after['named']['shot.png'] == small, 'also in a run that stays'); need(disk.smaller_png(small) is None and disk.smaller_png(picture()[:-30]) is None and disk.smaller_png(b'no picture') is None, 'a picture that is small already, a broken one and another file are left alone')
        hole = t / 'hole/h'; hole.parent.mkdir(); hole.touch(); linux or subprocess.run(['fsutil', 'sparse', 'setflag', str(hole)], capture_output=True)
        os.truncate(hole, 1 << 30) if linux else subprocess.run(['fsutil', 'file', 'seteof', str(hole), str(1 << 30)], capture_output=True)      # Python itself writes zeros on Windows
        need(hole.stat().st_size == 1 << 30 and disk.size(str(hole.parent)) < 1 << 20, 'a file with holes counts as what it takes'); need(disk.newest(str(R['plain'])) < time.time() - 8 * 3600, 'its own work does not make a run look new'); os.environ['TMX_DISK_LIMIT'] = '0.0000001'; disk.clean(port, say=lambda *a, **k: None); del os.environ['TMX_DISK_LIMIT']; now = files(R['plain'])
        need(set(now) == STAY, 'over the limit an old run keeps logs of any length, notes, settings, small files and saves, wherever they lie'); need(set(files(R['named'])) == set(before['named']) and set(files(R['hung'])) == set(before['hung']) and files(fresh) == before['fresh'], 'and runs that are kept or new lose nothing for it')
        s = port / 'build/runs/again'; run(port, 'again'); disk.clean(port, say=lambda *a, **k: None); run(port, 'again'); disk.clean(port, say=lambda *a, **k: None); need({p.name for p in (s / 'user/dev_hdd0').iterdir()} == {'home', 'game_small_files', 'game_small_files_2'}, 'a folder that is used and cleared again never has half a game in it')
        w = run(port, 'ready'); disk.clean(port, say=lambda *a, **k: None, waiting=time.time() - 8 * 3600); need((w / 'user/dev_hdd1').exists(), 'while a run waits for its turn since long, what it has made ready stays'); disk.clean(port, say=lambda *a, **k: None); need(not (w / 'user/dev_hdd1').exists(), 'and goes when nobody waits')
        if not linux:
            g = run(port, 'open') / 'user/dev_hdd0/game/ABCD12345/USRDIR'; f = open(g / 'state.dat', 'rb'); disk.clean(port, say=lambda *a, **k: None); f.close(); need((g / 'big.pak').exists(), 'a game folder with an open file is left whole')
            far2 = t / 'far2'; put(far2 / 'system/m7/t.exe'); age(far2); other = t / 'port2'; put(other / 'game.txt'); (other / 'build/runs').mkdir(parents=True); subprocess.run(['cmd', '/c', 'mklink', '/J', str(other / 'build/tests'), str(far2)], capture_output=True); disk.clean(other, say=lambda *a, **k: None); need((other / 'build/tests/system').exists() and (far2 / 'system/m7/t.exe').exists(), 'build/tests that is a link is not followed')
        sys.path.insert(0, str(DISK.parent)); import run_queue; run_queue.HOME = t / 'q2'; run_queue.HOME.mkdir(); put(run_queue.HOME / 'waiting.1'); held = run_queue.take(put(run_queue.HOME / 'waiting.2', old=OLD + 100)); need(abs(run_queue.oldest_waiting() - OLD - 100) < 2 and not (run_queue.HOME / 'waiting.1').exists(), 'only who still waits counts as waiting'); held.close()
        # through the queue: once an hour, never with an effect on the run's result
        go = lambda *c, **e: subprocess.run([sys.executable, str(KIT / 'tools/run_queue.py'), sys.executable, '-c', *c], cwd=port, env={**os.environ, 'PORT_QUEUE': str(t / 'queue'), **e}, capture_output=True, text=True)
        a = run(port, 'later'); mark = port / 'build/runs/.disk'; 
        if not linux:
            r = go('import sys; sys.exit(5)', TMX_DISK='off'); need(r.returncode == 5 and (a / 'user/dev_hdd1').exists(), 'TMX_DISK=off turns it off'); r = go('import sys; sys.exit(5)'); need(r.returncode == 5 and not (a / 'user/dev_hdd1').exists(), "after a run the queue clears, and passes on the run's own exit code")
            b = run(port, 'later2'); go('pass'); need((b / 'user/dev_hdd1').exists(), 'not again within the hour'); os.utime(mark, (OLD, OLD)); go('pass'); need(not (b / 'user/dev_hdd1').exists(), 'again after it')
            os.utime(mark, (OLD, OLD)); run(port, 'pipe'); p = subprocess.Popen([sys.executable, str(KIT / 'tools/run_queue.py'), sys.executable, '-c', 'import sys; sys.exit(5)'], cwd=port, env={**os.environ, 'PORT_QUEUE': str(t / 'queue'), 'TMX_DISK_LIMIT': '0'}, stdout=subprocess.PIPE, stderr=subprocess.PIPE); p.stdout.close(); p.stderr.close(); need(p.wait() == 5, 'the exit code comes through when nobody reads what is said'); need(not list((t / 'queue').glob('waiting.*')), 'and nobody is left waiting')
        if linux: disk.newest = real
MISTAKES = [('[real(q, s), ', '[s.st_size, ', 'holes'), ('t >= quiet', 'False', 'fresh'), ("e.name.lower() in names or ", '', 'named'), ("os.path.exists(e.path + os.sep + 'keep.txt') or evidence", 'evidence', 'keep'), (" or evidence(e.path): continue", ': continue', 'hang'), ('and not re.search(rb', 'or re.search(rb', 'end of time'), (" not SAVES.search(p[len(run):]) and 'dev_hdd'", " 'dev_hdd'", 'pictures of saves') , ('except Exception: pass  ', 'except OSError: pass  ', 'odd picture'), ('waiting or time.time()', 'time.time()', 'waiting'), ("[] if link(port / 'build/tests') else ", '', 'link of tests'), (' and not SAVE_NAME.search(q[len(p):])', '', 'save by name'), ("while os.path.lexists(to): k += 1", 'while False: k += 1', 'second name'), ("d in ('tools', 'tests', 'docs', 'measure')", "d in ()", 'deep names'), ("if link(e.path): yield e.path, s, 'link'; continue", '', 'links'), ('if seen >= links', '', 'size'), ("at(s, kind) for _", "s.st_mtime for _", 'copied'),
    ("try: os.rename(p, to)", 'try: to = p', 'half an installation'), ('(home|savedata|saves?|trophy|', '(home|', 'saves'), ('before[k + 1::row] = bytes(h)', 'pass', 'picture'), ("(b'\\x01' if back < row else b'\\x02')", "b'\\x02'", 'filter'), ('put_times(was)\n        if n: notes', 'pass\n        if n: notes', 'times'), ('newest(long(m)) < quiet', 'True', 'new mistakes'), ('< 3600: return', '< 0: return', 'hour'), ('s.st_size >= LARGE and', 'True and', 'progress')]
if __name__ == '__main__':
    if '--mutate' in sys.argv:
        from concurrent.futures import ThreadPoolExecutor
        text = DISK.read_text('utf8'); missed = 0
        def one(m):
            a, b, what = m
            if a not in text: return f'the text of "{what}" is not there'
            with tempfile.TemporaryDirectory() as t:
                shutil.copytree(KIT / 'tools', Path(t) / 'kit/tools', ignore=shutil.ignore_patterns('ninja', '__pycache__')); (Path(t) / 'kit/tests').mkdir(); shutil.copy2(__file__, Path(t) / 'kit/tests/disk_test.py'); (Path(t) / 'kit/tools/disk.py').write_text(text.replace(a, b), 'utf8'); r = subprocess.run([sys.executable, str(Path(t) / 'kit/tests/disk_test.py')], capture_output=True, text=True); return None if r.returncode else f'NOT NOTICED: {what}'
        with ThreadPoolExecutor(6) as ex: bad = [x for x in ex.map(one, MISTAKES) if x]
        print(*bad, f'{len(MISTAKES) - len(bad)} of {len(MISTAKES)} mistakes noticed', sep='\n'); sys.exit(bool(bad))
    test(); print('all right' if not failed else f'{failed} wrong'); sys.exit(failed != 0)
