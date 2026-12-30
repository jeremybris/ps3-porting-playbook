"""tools/built_with.py: an old library of translated code is noticed before the runtime is linked with it. Needs no game: python tests/built_with_test.py"""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path
KIT = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(KIT / 'tools')); import built_with as b; failed = 0
def need(right, what):
    global failed; failed += not right; print('right' if right else 'WRONG', what)
with tempfile.TemporaryDirectory() as t:
    t = Path(t); inc = t / 'include'; shutil.copytree(KIT / 'runtime/include', inc); code = t / 'code'; code.mkdir(); (code / 'p00.cpp').write_text('int a;\n'); lib = t / 'spu.lib'; ask = lambda: b.stale(lib, inc, code)
    need('not there' in ask(), 'a library that is missing'); lib.write_bytes(b'x'); need('nobody noted' in ask(), 'a library from before these notes'); b.made(lib, inc); os.utime(code / 'p00.cpp', (1e9, 1e9)); need(ask() == '', 'a library that fits')
    h = inc / 'tmx/spu.h'; old = h.read_bytes(); h.write_bytes(old.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')); need(ask() == '', 'other line ends are no change')
    h.write_bytes(old + b'// one field more\n'); need('other headers' in ask(), 'a header has changed'); b.made(lib, inc); need(ask() == '', 'built again'); os.utime(code / 'p00.cpp', (4e9, 4e9)); need('older than the code' in ask(), 'the code was translated again')
    before = b.flag(inc); h.write_bytes(old); os.utime(h, (1e9, 1e9)); need(b.flag(inc) != before and b.flag(inc) == b.flag(KIT / 'runtime/include'), 'other content under an old time is another command')
    for s in ('build_game.py', 'build_spu.py'): need('built_with.flag(' in next(l for l in (KIT / 'tools' / s).read_text('utf8').split('\n') if 'command = "{where.CLANG_CL}"' in l), f'{s} has it in its command')
    need("built_with.check(" in (KIT / 'launcher/build.py').read_text('utf8'), 'launcher/build.py developer asks too')
    hooks = t / 'hooks.txt'; hooks.write_text('; a list\n10A20 ; one\n\n  0010b30\n'); emit = (KIT / 'tools/ppu/emit.cpp').read_text('utf8'); line = emit[emit.index('"{ tmx::Fn* h = tmx::g_code[(0x%X') + 1:].split('\\n"')[0]      # the line as the translator writes it
    (code / 'p01.cpp').write_text(line.replace('%X', '10A20', 1).replace('%08X', '00010A20') + '\n'); need(b.unhooked(hooks, code) == [0x10B30], 'a function that was put on the list after the translation'); (code / 'p02.cpp').write_text(line.replace('%X', '10B30', 1).replace('%08X', '00010B30') + '\n')
    need(b.unhooked(hooks, code) == [] and b.unhooked(None, code) == [], 'translated again, or no list at all'); need('built_with.unhooked(' in (KIT / 'tools/build_game.py').read_text('utf8'), 'build_game.py asks')
    port = t / 'port'; shutil.copytree(KIT / 'template', port); r = subprocess.run([sys.executable, str(KIT / 'tools/build_runtime.py')], cwd=port, capture_output=True, text=True); need(r.returncode != 0 and 'build_game.py and tools/build_spu.py' in r.stderr and not (port / 'build/runtime/build.ninja').exists(), 'build_runtime.py asks before it builds: ' + (r.stderr.strip().splitlines() or ['nothing said'])[-1][:150])
print('all right' if not failed else f'{failed} wrong'); sys.exit(failed != 0)
