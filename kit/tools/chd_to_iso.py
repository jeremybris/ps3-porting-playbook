"""chd_to_iso.py IN.chd OUT.iso     unpacks a disc image that is packed as a CHD, for the work on a port (the setups read a CHD as it is). Works in Windows and Linux, about 60 MB a second
Reads with launcher/src/chd.c, as the setups do, and compares the whole image with the sum in the head of the CHD. IN is only read. OUT must not be there yet"""
import ctypes as C, hashlib, os, subprocess, sys, tempfile
from pathlib import Path
def library(d):
    K = Path(__file__).resolve().parents[1]; src = [str(K / 'launcher/src/chd.c'), str(K / 'third_party/libchdr/all.c')]
    if os.name != 'nt': o = d / 'chd.so'; subprocess.run(['bash', str(K / 'linux_setup/pack/disc_chd.sh'), str(o)], check=True, stdout=subprocess.DEVNULL); return C.CDLL(str(o))
    import where
    env = dict(os.environ) | dict(l.split('=', 1) for l in subprocess.run(f'"{where.VCVARS}" >nul && set', shell=True, capture_output=True, text=True).stdout.splitlines() if '=' in l); o = d / 'chd.dll'
    r = subprocess.run([str(where.CLANG_CL), '-nologo', '-O2', '-MT', '-w', '-LD', '-D_CRT_SECURE_NO_WARNINGS', f'-I{K}/third_party', f'-Fo{d}/', f'-Fe{o}', *src, '-link', *(f'-export:disc_chd_{x}' for x in ('open', 'bytes', 'read', 'close'))], env=env, capture_output=True, text=True, errors='replace')
    if r.returncode: sys.exit(r.stdout[-2000:] + r.stderr[-2000:])
    return C.CDLL(str(o))
def unpack(at, to, tell=lambda done, all_: None):
    P = C.c_void_p; READ = C.CFUNCTYPE(C.c_int, P, C.c_uint64, P, C.c_size_t); d = tempfile.TemporaryDirectory(prefix='chd_', ignore_cleanup_errors=True); L = library(Path(d.name)); L.disc_chd_open.restype = P; L.disc_chd_open.argtypes = READ, P, C.c_uint64, P; L.disc_chd_bytes.restype = C.c_uint64; L.disc_chd_bytes.argtypes = P,; L.disc_chd_read.argtypes = P, C.c_uint64, P, C.c_size_t; L.disc_chd_close.argtypes = P,
    with open(at, 'rb', buffering=0) as f:
        head = f.read(124)
        def read(_u, a, b, n):
            f.seek(a); v = memoryview((C.c_char * n).from_address(b)).cast('B')
            while v and (k := f.readinto(v)): v = v[k:]
            return not v
        keep = READ(read); why = C.c_int(); c = L.disc_chd_open(keep, None, os.fstat(f.fileno()).st_size, C.byref(why))
        if not c: return {1: 'it is damaged, not complete, or no CHD at all', 2: 'it is of another kind: only what "chdman createdvd" makes from a whole image can be read'}.get(why.value, 'not enough memory')
        size = L.disc_chd_bytes(c); b = (C.c_char * (8 << 20))(); sum_ = hashlib.sha1(); done = 0; part = Path(str(to) + '.part')
        try:
            with open(part, 'wb') as o:
                while done < size:
                    n = min(len(b), size - done)
                    if not L.disc_chd_read(c, done, b, n): return f'it is damaged at {done}'
                    v = memoryview(b)[:n]; sum_.update(v); o.write(v); done += n; tell(done, size)
            if any(head[64:84]) and sum_.digest() != head[64:84]: return 'what comes out is not what was packed: the sum is another one'
            os.rename(part, to); return None
        finally: L.disc_chd_close(c); part.unlink(missing_ok=True)
if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit(__doc__)
    if Path(sys.argv[2]).exists(): sys.exit(f'{sys.argv[2]} is there already')
    last = [0]
    def tell(a, n):
        if a * 10 // n > last[0]: last[0] = a * 10 // n; print(f'{last[0] * 10} %', flush=True)
    if w := unpack(sys.argv[1], Path(sys.argv[2]), tell): sys.exit(f'{sys.argv[1]}: {w}')
    print('right, every byte:', sys.argv[2])
