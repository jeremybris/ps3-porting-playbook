"""tools/build_game.py reads the header of a translated program once for all its files: python tests/build_game_test.py [BUILD_GAME.PY]        needs no game; some seconds
A made-up program is built with a header that can be read once, then with a changed one, then with one that cannot be read alone."""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path
K = Path(__file__).resolve().parents[1]; TOOL = Path(sys.argv[1]).resolve() if sys.argv[1:] else K / 'tools/build_game.py'; bad = 0
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
with tempfile.TemporaryDirectory() as T:
    G = Path(T) / 'game'; shutil.copytree(K / 'template', G); (G / 'kit.txt').write_text(str(K)); g = G / 'generated/ppu'; g.mkdir(parents=True); O = G / 'build/game'
    def program(first='', more=''): (g / 'ppu_all.h').write_text(f'#pragma once\n{more}#include <tmx/ppu.h>\nusing namespace tmx;\n'); [(g / f'ppu_{k:04}.cpp').write_text(f'{first}#include "ppu_all.h"\nTM_FUNC(f_{k}) {{ c.r[3] = ld32(m + (u32)(c.r[4] + {k})) + extra; }}\n') for k in range(4)]
    def build(): r = subprocess.run([sys.executable, '-B', str(TOOL), '3'], cwd=G, env={**os.environ, 'PORT_GAME': str(G)}, capture_output=True, text=True); return r.returncode, r.stdout + r.stderr
    objects = lambda: {p.name: (lambda b: b[:4] + b[8:])(p.read_bytes()) for p in (O / 'ppu').glob('ppu_0*.obj')}      # without the time at which they were made
    program(more='static const unsigned extra = 7;\n'); r, s = build(); say(not r and (O / 'ppu.lib').exists(), 'it is built' + (f': {s[-600:]}' if r else '')); say((O / 'ppu/ppu_all.h.pch').exists() and '-Yuppu_all.h' in (O / 'build.ninja').read_text(), 'with the header read once'); once = objects()
    r, s = build(); say('no work to do' in s, 'a second time there is nothing to do'); program(more='static const unsigned extra = 8;\n'); r, s = build(); changed = objects(); say(not r and len(changed) == 4 and all(changed[n] != once[n] for n in once), 'a changed header reaches every file')
    shutil.rmtree(O); program('#define KNOWN\n', '#ifndef KNOWN\n#error alone\n#endif\nstatic const unsigned extra = 7;\n'); r, s = build(); say(not r and (O / 'ppu.lib').exists() and 'every file reads it by itself' in s, 'a header that cannot be read once is read by every file' + (f': {s[-600:]}' if r else '')); say(objects() == once and len(once) == 4, 'and the objects are the same except their time')
print('all right' if not bad else f'{bad} bad'); sys.exit(bad != 0)
