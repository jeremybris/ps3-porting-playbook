"""tools/where.py finds ninja where it is: in Visual Studio first, else on the PATH (winget and MSYS2 put it there). Needs no game: python tests/where_test.py"""
import os, subprocess, sys, tempfile
from pathlib import Path
WHERE = Path(__file__).resolve().parents[1] / 'tools/where.py'; failed = 0
def ask(path, visual_studio):
    e = {k: v for k, v in os.environ.items() if k.upper() not in ('PATH', 'PROGRAMFILES', 'PROGRAMFILES(X86)')}; e.update({'PATH': str(path), 'ProgramFiles': str(visual_studio), 'ProgramFiles(x86)': str(visual_studio)})
    r = subprocess.run([sys.executable, str(WHERE), 'ninja'], env=e, capture_output=True, text=True); return r.returncode, r.stdout.strip(), r.stderr
def need(right, what):
    global failed; failed += not right; print('right' if right else 'WRONG', what)
with tempfile.TemporaryDirectory() as t:
    t = Path(t); own = t / 'on the path'; vs = t / 'programs'; empty = t / 'empty'; inside = vs / 'Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja'
    for d in (own, inside, empty): d.mkdir(parents=True)
    for d in (own, inside): (d / 'ninja.exe').write_bytes(b'')
    if (WHERE.parent / 'ninja/ninja.exe').exists(): sys.exit('not tested: this kit has a ninja of its own, which comes first')
    c, o, _ = ask(own, empty); need(c == 0 and Path(o) == own / 'ninja.exe', 'a ninja that is only on the PATH is found')
    c, o, _ = ask(own, vs); need(c == 0 and Path(o) == inside / 'ninja.exe', 'the one of Visual Studio comes first')
    c, o, e = ask(empty, empty); need(c != 0 and 'ninja was not found' in e, 'without any, it says so')
print('all right' if not failed else f'{failed} wrong'); sys.exit(failed != 0)
