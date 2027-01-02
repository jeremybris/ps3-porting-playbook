"""Compiles the translated program, generated/ppu, into build/game/ppu.lib, and further programs of game.txt into libraries of their own: python ../kit/tools/build_game.py [JOBS]    in the folder of the game (first: tools/translate_game.py)"""
import os, subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent)); import built_with, game_file, where; K = where.enter().as_posix(); G = game_file.make()
for x in G.programs:
    if w := built_with.unhooked(x.hooks, x.code): sys.exit(f'{x.hooks}: not in the translated code of {x.code}: ' + ' '.join(f'{a:X}' for a in w) + '\nfirst: tools/translate_game.py ppu')
O = Path(os.environ.get('TMX_GAME_OUT', 'build/game')); GO = O.as_posix(); O.mkdir(parents=True, exist_ok=True)
flags = '-nologo -std:c++20 -O2 -arch:AVX2 -clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS ' + os.environ.get('TMX_FLAGS_MORE', '')      # TMX_FLAGS_MORE, TMX_GAME_OUT: a special build (tools/pgo.sh) beside the usual one
HEADER = 'ppu_all.h'                                                  # every file of a program begins with it. Read once (-Yc) and used for the others (-Yu) it saves a fifth of the time; the objects are the same but for the time that stands in every one
def recipe(pch):
    n = f'''ninja_required_version = 1.10
builddir = {GO}
rule cc
  command = "{where.CLANG_CL}" {flags} {built_with.flag(f'{K}/runtime/include')} -I{K}/runtime/include -c $in -Fo$out -showIncludes
  deps = msvc
  description = $in
rule head
  command = "{where.CLANG_CL}" {flags} {built_with.flag(f'{K}/runtime/include')} -I{K}/runtime/include -I$folder -Yc{HEADER} -Fp$out -c $in -Fo$out.obj -showIncludes
  deps = msvc
  description = $out
rule with_head
  command = "{where.CLANG_CL}" {flags} {built_with.flag(f'{K}/runtime/include')} -I{K}/runtime/include -Yu{HEADER} -Fp$head -c $in -Fo$out -showIncludes
  deps = msvc
  description = $in
rule lib
  command = "{where.LLVM_LIB}" -nologo -out:$out @$out.rsp
  rspfile = $out.rsp
  rspfile_content = $in_newline
'''
    for x in G.programs:
        d = Path(x.code); src = sorted(d.glob('ppu_*.cpp')); h = f'{GO}/{d.name}/{HEADER}'
        if pch: (O / d.name).mkdir(exist_ok=True); c = O / d.name / 'header.cpp'; c.exists() or c.write_text(f'#include "{HEADER}"\n'); n += f'build {h}.pch: head {h[:-len(HEADER)]}header.cpp\n  folder = {d.as_posix()}\n'
        for s in src: n += f'build {GO}/{d.name}/{s.stem}.obj: ' + (f'with_head {s.as_posix()} | {h}.pch\n  head = {h}.pch\n' if pch else f'cc {s.as_posix()}\n')
        n += f'build {GO}/{d.name}.lib: lib ' + ' '.join(f'{GO}/{d.name}/{s.stem}.obj' for s in src) + '\n'
    (O / 'build.ninja').write_text(n, newline='\n')
def ninja(*what): return subprocess.call([where.NINJA, '-f', O / 'build.ninja', '-j', sys.argv[1] if len(sys.argv) > 1 else '24', '-k', '20', *what])
recipe(True)
if ninja(*(f'{GO}/{Path(x.code).name}/{HEADER}.pch' for x in G.programs)): print(f'{HEADER} cannot be read once for all: every file reads it by itself'); recipe(False)
r = ninja()
if not r: [built_with.made(O / f'{Path(x.code).name}.lib', f'{K}/runtime/include') for x in G.programs]
sys.exit(r)
