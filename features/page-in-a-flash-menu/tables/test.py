"""Compiles page_made.cpp and runs it, then with planted mistakes in page_movie.h, each of which it has to notice: python features/page-in-a-flash-menu/tables/test.py"""
import subprocess, sys, tempfile
from pathlib import Path
H = Path(__file__).resolve().parent; sys.path.insert(0, str(H.parents[2] / 'kit/tools')); import where
def run(text):
    with tempfile.TemporaryDirectory() as d:
        d = Path(d); (d / 'page_movie.h').write_text(text, 'utf8', newline='\n'); (d / 'page_made.cpp').write_bytes((H / 'page_made.cpp').read_bytes()); (d / 'run.bat').write_text(f'@call "{where.VCVARS}" >nul 2>nul\n@"{where.CLANG_CL}" -nologo -std:c++20 -O1 -EHsc -W4 -D_CRT_SECURE_NO_WARNINGS page_made.cpp -Fe:made.exe || exit /b 9\n@.\\made.exe\n')
        r = subprocess.run(['cmd', '/c', str(d / 'run.bat')], cwd=d, capture_output=True, text=True); assert r.returncode != 9, r.stdout + r.stderr; return r.returncode, r.stdout.strip()
good = (H / 'page_movie.h').read_text('utf8'); r, said = run(good); print(said); bad = r != 0
MISTAKES = [('size + more.size()), 2); done = true', 'size), 2); done = true'), ('(uint32_t)(size + more.size()), 4); put(d, 4', '(uint32_t)size, 4); put(d, 4'), ('put(d, 4, low(d, 4, 4) + (uint32_t)more.size(), 4); n++', 'n++'), ('(to ? 1 : -1)', '1'), ('if (from == to) continue;', ''),
    ('low(d, last + 2, 4), end = last', 'low(d, last + 2, 4), end = 1 + last'), ('put(c.d, c.d.size() - 2, (uint32_t)ours.size(), 2);', ''), ('put(d, last + 2, (uint32_t)(size + c.d.size()), 4);', ''),     ('if (v != (int16_t)v) throw std::runtime_error("a jump gets too long");', ''), ('if (i < pool.size()) s = pool[i];', ''), ('s == second && before == first', 's == second')]
from concurrent.futures import ThreadPoolExecutor
def planted(m): assert m[0] in good, m[0]; return run(good.replace(*m))[0] != 0
with ThreadPoolExecutor(3) as e: seen = list(e.map(planted, MISTAKES))
for m, s in zip(MISTAKES, seen):
    if not s: bad = True; print('NOT NOTICED:', m)
print(f'{sum(seen)} of {len(seen)} planted mistakes noticed'); sys.exit(bad)
