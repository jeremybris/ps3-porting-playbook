"""Keeps the test runs of a port from filling the drive. tools/run_queue.py does it by itself after a run, at most once an hour; by hand, in the folder of a port:
    python disk.py                      what takes the space (changes nothing)
    python disk.py --clean              what the queue does, now and without its time limit
    python disk.py --all FOLDER [--clean]    the same for every port in FOLDER
    python disk.py keep RUN "why"       this run stays as it is (writes build/runs/RUN/keep.txt; delete that file when it is no longer needed)
It works only in build/runs/NAME and on the folders of planted mistakes in build/tests (m12, m_input3), and only where nothing has changed for QUIET hours (counted back from when the oldest run that still waits in the queue asked for its turn: it may have its folder ready):
  1. what the next start makes again goes: the temporary drive (dev_hdd1), the driver's store (pipelines), files of 8 MB and more of installed game data (dev_hdd0/game), unless their name speaks of a save. The rest of it stays, under the name `game_small_files`: some games keep progress there.
  2. pictures (PNG) that are stored without compression are written again compressed: the same points, usually half the size.
  3. if all runs that are not kept are together still over LIMIT, the oldest lose the rest: pictures, recordings, stores. Logs, notes, settings, small files and saves (below `home`, `savedata`, `saves` or `trophy`) always stay.
Never touched by 1 and 3: a run with keep.txt, a run that left a hang or a crash (a file hang*, crash*, *.dmp, or a line STOPPED: in its log that is not the end of its time), and a run that a script, a test or a note of the port names as runs/NAME. A name that a script puts together is not seen: use `keep`.
Links are never followed and never emptied. TMX_DISK=off turns it off; TMX_DISK_LIMIT=GB is another limit."""
import os, re, shutil, stat, struct, sys, time, zlib
from pathlib import Path
QUIET = 6.0; LIMIT = 15.0; LARGE = 8 << 20; SECONDS = 30; GB = 1e9      # hours; GB for all runs of a port; installed files from this size; the longest a queue waits for it
REMADE = ('pipelines', 'pipelines_late')
TEXT = re.compile(r'(?i)\.(txt|log|out|err|csv|json|xml|md|ini|cfg|toml|yml|sh|bash|py|ps1|bat|cmd|c|cc|cpp|h|hpp|inc|glsl|diff|patch)$'); SMALL = 65536; SAVES = re.compile(r'(?i)[\\/](home|savedata|saves?|trophy|game_small_files[_\d]*)[\\/]'); SAVE_NAME = re.compile(r'(?i)save|profile|progress'); FAULT = re.compile(r'(?i)^(hang|crash).*|.*\.dmp$'); PLANTED = re.compile(r'm(_[a-z]+)?\d+$')
def long(p): p = os.path.abspath(p); return '\\\\?\\' + p if os.name == 'nt' and not p.startswith('\\\\') else p      # Windows: paths above 260 characters too
def link(p):
    try: s = os.lstat(p)
    except OSError: return True
    return stat.S_ISLNK(s.st_mode) or bool(getattr(s, 'st_file_attributes', 0) & 0x400)      # a junction is no symbolic link for Python, but a reparse point
def inside(p):                                                          # (path, lstat) of everything below, never through a link; folders too
    todo = [p]
    while todo:
        try: found = list(os.scandir(todo.pop()))
        except OSError: continue
        for e in found:
            try: s = os.lstat(e.path)
            except OSError: continue
            if link(e.path): yield e.path, s, 'link'; continue
            if stat.S_ISDIR(s.st_mode): todo.append(e.path); yield e.path, s, 'folder'
            else: yield e.path, s, 'file'
def newest(p):                                                          # a copied file keeps its old time; the folder it was copied into does not, and a copied folder was made now (Windows: ctime is that; Linux: the last change of anything)
    at = lambda s, kind: max(s.st_mtime, s.st_ctime) if kind != 'file' or os.name != 'nt' else s.st_mtime
    return max([at(os.lstat(p), 'folder'), *(at(s, kind) for _, s, kind in inside(p))])
def times(p): return [(q, s.st_atime, s.st_mtime) for q, s, kind in [(p, os.lstat(p), 'folder'), *inside(p)] if kind == 'folder']
def put_times(was):                                                     # our own work must not make an old run look new
    for q, a, m in was:
        try: os.utime(q, (a, m))
        except OSError: pass
def real(p, s):                                                         # a file with holes (or one that Windows compresses) takes less than its length
    if os.name != 'nt': return min(s.st_size, s.st_blocks * 512)
    if not getattr(s, 'st_file_attributes', 0) & 0xA00: return s.st_size
    import ctypes; f = ctypes.windll.kernel32.GetCompressedFileSizeW; f.argtypes = [ctypes.c_wchar_p, ctypes.POINTER(ctypes.c_uint32)]; f.restype = ctypes.c_uint32; high = ctypes.c_uint32(); low = f(p, ctypes.byref(high)); return min(s.st_size, high.value << 32 | low)
def size(p):                                                            # bytes that become free: a file with a second name elsewhere gives nothing back
    names, n = {}, 0
    for q, s, kind in ([(p, os.lstat(p), 'file')] if os.path.isfile(p) else inside(p)):
        if kind == 'file': names.setdefault((s.st_dev, s.st_ino), [real(q, s), s.st_nlink, 0])[2] += 1
    return sum(b for b, links, seen in names.values() if seen >= links)
def remove(p):
    if link(p): return
    def again(f, q, _):
        try: os.chmod(q, stat.S_IWRITE); f(q)
        except OSError: pass
    if os.path.isdir(p): shutil.rmtree(p, onerror=again)                # leaves links' targets alone: rmtree takes the link away, not what is behind it
    else:
        try: os.remove(p)
        except OSError: again(os.remove, p, None)
def port_of(folder='.'):
    p = Path(folder).resolve(); return p if (p / 'game.txt').is_file() and (p / 'build/runs').is_dir() and not link(p / 'build') and not link(p / 'build/runs') else None
def named(port):                                                        # the runs that a script, test or note names
    out = set()
    for d in ('', 'tools', 'tests', 'docs', 'build', 'build/runs', 'measure', 'analysis'):
        if d and link(long(port / d)): continue
        files = [p for p, _, kind in inside(long(port / d)) if kind == 'file'] if d in ('tools', 'tests', 'docs', 'measure') else [e.path for e in os.scandir(long(port / d)) if e.is_file()]
        for p in files:
            if re.search(r'(?i)\.(sh|py|ps1|bat|cmd|md|txt|toml|json)$', p) and os.path.basename(p) != 'cleaned.txt' and os.path.getsize(p) < 4 << 20:
                text = Path(p).read_text('utf8', 'replace'); out |= set(re.findall(r'runs[/\\]+([\w.-]+)', text))
                if d == 'build/runs': out |= set(re.findall(r'[\w.-]+', text)) if re.search(r'(?i)\.(sh|py|ps1|bat|cmd)$', p) else set()      # a script that lies among the runs names them without the folder
    return {n.rstrip('.').lower() for n in out}
def evidence(run):
    for p, s, kind in inside(run):
        if kind != 'file' or '\\dev_hdd' in p.replace('/', '\\'): continue
        if FAULT.match(os.path.basename(p)): return True
        if re.search(r'(?i)\.(txt|log|out)$', p):                       # the runtime ends with a line of this kind; `N seconds are over` is a run that was to end then
            try:
                with open(p, 'rb') as f:
                    if any(b'STOPPED:' in l and not re.search(rb'STOPPED: [\d.]+ seconds are over', l) for l in f): return True
            except OSError: return True
    return False
# ---- 2: a picture that was stored row by row without a filter and without compression (as surfaces.cpp writes it)
def smaller_png(d):
    if d[:8] != b'\x89PNG\r\n\x1a\n' or d[12:16] != b'IHDR': return None
    w, h, bits, kind, _, _, lace = struct.unpack('>IIBBBBB', d[16:29]); at = 8; data = []; rest = []
    while at + 12 <= len(d):
        n, name = struct.unpack('>I4s', d[at:at + 8]); body = d[at + 8:at + 8 + n]
        if len(body) < n: return None
        (data if name == b'IDAT' else rest).append(body if name == b'IDAT' else name); at += 12 + n
    if (bits, kind, lace) != (8, 2, 0) or rest != [b'IHDR', b'IEND'] or not data or data[0][2] & 7 > 1: return None      # bits 1-2 of the first block: 0 = stored
    try: raw = zlib.decompress(b''.join(data))
    except zlib.error: return None
    row = w * 3 + 1
    if len(raw) != row * h or any(raw[::row]): return None
    def less(back):                                                     # every byte minus the one `back` bytes before it, all at once: bytes side by side in one large number
        x = int.from_bytes(raw, 'big'); before = bytearray(bytes(back) + raw[:-back])
        if back < row:
            for k in range(back): before[k + 1::row] = bytes(h)         # the first point of a row has none before it
        before[::row] = bytes(h); y = int.from_bytes(before, 'big'); top = int.from_bytes(b'\x80' * len(raw), 'big'); low = top ^ int.from_bytes(b'\xff' * len(raw), 'big')
        out = bytearray((((x | top) - (y & low)) ^ ((x ^ y ^ top) & top)).to_bytes(len(raw), 'big')); out[::row] = (b'\x01' if back < row else b'\x02') * h; return bytes(out)
    best = min((less(3), less(row)), key=lambda r: len(zlib.compress(r, 1))); chunk = lambda name, b: struct.pack('>I', len(b)) + name + b + struct.pack('>I', zlib.crc32(name + b))
    out = d[:8] + chunk(b'IHDR', d[16:29]) + chunk(b'IDAT', zlib.compress(best, 6)) + chunk(b'IEND', b''); return out if len(out) < len(d) else None
def squeeze(p, s):
    if s.st_nlink > 1: return 0
    d = Path(p).read_bytes(); n = smaller_png(d)
    if not n: return 0
    t = f'{p}.{os.getpid()}.new'
    try: Path(t).write_bytes(n); os.utime(t, (s.st_atime, s.st_mtime)); os.replace(t, p); return len(d) - len(n)
    finally:
        if os.path.exists(t): os.remove(t)
# ----
def clean(port, seconds=None, say=print, waiting=None):                               # -> bytes that became free, and whether it came to its end
    runs = Path(long(port / 'build/runs')); begun = time.monotonic(); late = lambda: seconds is not None and time.monotonic() - begun > seconds; quiet = min(time.time(), waiting or time.time()) - QUIET * 3600; free = 0; notes = []
    def gone(p): nonlocal free; n = size(p); remove(p); n -= size(p) if os.path.lexists(p) else 0; free += n; return n
    for t in [] if link(port / 'build/tests') else (port / 'build/tests').glob('*'):                          # planted mistakes that a test has left
        for m in (list(t.iterdir()) if t.is_dir() and not link(t) else []):
            if late(): return free, False
            if PLANTED.fullmatch(m.name) and m.is_dir() and not link(m) and newest(long(m)) < quiet: gone(long(m))
    names = named(port); own = []; rested = []
    for e in os.scandir(runs):
        if late(): return free, False
        if link(e.path) or not e.is_dir(): continue
        t = newest(e.path)
        if t >= quiet: continue
        rested.append(e.path)
        if e.name.lower() in names or os.path.exists(e.path + os.sep + 'keep.txt') or evidence(e.path): continue
        own.append((t, e.path)); n = 0; was = times(e.path)
        for p, s, kind in list(inside(e.path)):
            if late(): break
            base = os.path.basename(p); up = os.path.basename(os.path.dirname(p))
            if kind == 'folder' and base == 'dev_hdd1': n += gone(p)
            elif kind == 'file' and base in REMADE: n += gone(p)
            elif kind == 'folder' and base == 'game' and up == 'dev_hdd0':
                big = lambda p: [q for q, s, k in inside(p) if k == 'file' and s.st_size >= LARGE and not SAVE_NAME.search(q[len(p):])]
                if big(p):                                              # another name first: a start from this folder installs again and never finds half of it
                    to = os.path.join(os.path.dirname(p), 'game_small_files'); k = 1; old = [(q.replace(p, to), a, m) for q, a, m in was if q == p or q.startswith(p + os.sep)]
                    while os.path.lexists(to): k += 1; to = os.path.join(os.path.dirname(p), f'game_small_files_{k}')
                    try: os.rename(p, to)
                    except OSError: continue                            # something in it is in use
                    for q in big(to): n += gone(q)
                    put_times([(q.replace(os.path.join(os.path.dirname(p), 'game_small_files'), to, 1), a, m) for q, a, m in old])
        if n: put_times(was)
        if n: notes.append(f'{os.path.basename(e.path)}: {n / GB:.2f} GB that a start makes again')
    limit = float(os.environ.get('TMX_DISK_LIMIT') or LIMIT) * GB; total = sum(size(p) for _, p in own)      # what is kept does not push the others out
    for t, run in sorted(own):
        if total <= limit or late(): break
        n = 0; was = times(run)
        for p, s, kind in list(inside(run)):
            if kind == 'file' and not TEXT.search(p) and (s.st_size >= SMALL or p.lower().endswith('.png')) and not SAVES.search(p[len(run):]): n += gone(p)
        total -= n; put_times(was)
        if n: notes.append(f'{os.path.basename(run)}: {n / GB:.2f} GB of pictures and recordings, over the limit')
    before = free
    for run in rested:
        if late(): break
        was = times(run); first = free
        for p, s, kind in inside(run):
            if late(): break
            if kind == 'file' and p.lower().endswith('.png') and s.st_size > SMALL and not SAVES.search(p[len(run):]) and 'dev_hdd' not in p[len(run):]:
                try: free += squeeze(p, s)
                except Exception: pass                                 # a picture of another kind, one that is open, a full drive: it stays as it is
        if free > first: put_times(was)
    if free > before: notes.append(f'pictures compressed: {(free - before) / GB:.2f} GB')
    if notes:
        with open(runs / 'cleaned.txt', 'a', encoding='utf8') as f: f.write(time.strftime('%Y-%m-%d %H:%M ') + '; '.join(notes) + '\n')
    if free > 5e7: say(f'(disk: {free / GB:.1f} GB of old test runs removed or made smaller, see build/runs/cleaned.txt. To keep a run as it is: python {Path(__file__).name} keep NAME "why")', flush=True)
    return free, not late()
def after_a_run(folder='.', waiting=None):                                            # for the queue: never an error, never long, once an hour (sooner when the time was not enough)
    say = lambda *a, **k: print(*a, file=sys.stderr, flush=True)        # not among what the command itself says
    try:
        port = port_of(folder); left = shutil.disk_usage(folder).free / GB
        if left < 50: say(f'(disk: only {left:.0f} GB are free on this drive. What takes the space: python {Path(__file__)})')
        if not port or os.environ.get('TMX_DISK') == 'off': return
        mark = port / 'build/runs/.disk'
        if mark.exists() and 0 <= time.time() - mark.stat().st_mtime < 3600: return
        mark.touch(); os.utime(mark)
        if not clean(port, SECONDS, say, waiting)[1]: t = time.time() - 3000; os.utime(mark, (t, t))
    except Exception as e: say(f'(disk: not cleaned: {e})')
def report(port):
    names = named(port); rows = []
    for d in ('build/runs', 'build/tests', 'build', 'dist', 'user', 'game'):
        try: found = list(os.scandir(long(port / d)))
        except OSError: continue
        if d in ('dist', 'user', 'game'): rows.append((size(long(port / d)), d, '')); continue
        for e in found:
            if d == 'build' and e.name in ('runs', 'tests') or link(e.path) or not e.is_dir(): continue
            why = '' if d != 'build/runs' else 'kept' if os.path.exists(e.path + os.sep + 'keep.txt') else 'named' if e.name.lower() in names else 'hang or crash' if evidence(e.path) else ''
            rows.append((size(e.path), f'{d}/{e.name}', why or ('a trial installation: delete it when the trial has passed' if d == 'build' and 'trial' in e.name else '')))
    print(f'{port.name}: {sum(r[0] for r in rows) / GB:.1f} GB, of it {sum(r[0] for r in rows if r[1].startswith("build/runs/")) / GB:.1f} in build/runs')
    for n, p, why in sorted(rows, reverse=True)[:12]:
        if n > 5e7: print(f'  {n / GB:7.2f} GB  {p}' + (f'  ({why})' if why else ''))
def main():
    a = sys.argv[1:]
    if a[:1] == ['keep'] and len(a) == 3:
        port = port_of(); run = port / 'build/runs' / a[1] if port and re.fullmatch(r'[^\\/:]+', a[1]) and a[1] not in ('.', '..') else None
        if not run or not run.is_dir(): sys.exit(f'there is no build/runs/{a[1]} here')
        (run / 'keep.txt').write_text(a[2] + '\n', encoding='utf8'); return
    ports = [port_of()]
    if a[:1] == ['--all'] and len(a) > 1: ports = [p for d in sorted(Path(a[1]).iterdir()) if d.is_dir() and not link(d) and (p := port_of(d))]; a = a[2:]
    if a not in ([], ['--clean']): sys.exit(__doc__)
    if not ports or not ports[0]: sys.exit('no port here: a folder with game.txt and build/runs is needed')
    for p in ports:
        try:
            if a:
                import run_queue; n, _ = clean(p, say=lambda *_, **k: None, waiting=run_queue.oldest_waiting()); print(f'{p.name}: {n / GB:.1f} GB freed', flush=True)
            else: report(p)
        except Exception as e: print(f'{p.name}: not done: {e}', flush=True)
if __name__ == '__main__': sys.exit(main())
