"""The large header that every file of a translated program begins with is read by the compiler once (src/prepare.cpp: Headers): python launcher/tests/header_test.py [--prepare PREPARE.CPP]        needs no game; --prepare: another one, for planted mistakes
A made-up program of a few files is compiled by the setup's own step, with a header that can be read once and with one that cannot. The objects have to be the same byte for byte except the time in them, and nothing of it may stay behind."""
import ctypes, re, shutil, subprocess, sys, tempfile
from pathlib import Path
R = Path(__file__).resolve().parents[1]; K = R.parent; sys.path.insert(0, str(K / 'tools')); import game_file, where; a = sys.argv[1:]; PREPARE = Path(a[a.index('--prepare') + 1]).resolve() if '--prepare' in a else R / 'src/prepare.cpp'; bad = 0
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
HEADER = '#pragma once\n%sstruct Ppu { unsigned long long r[32]; };\n' + ''.join(f'inline int small_{k}(int x) {{ return x * {k} + 1; }}\n' for k in range(200))
def installation(d, lonely):                                           # lonely: the header is refused when it is read alone, as happens if it cannot be made for whatever reason
    s = d / 'tools/code/split'; s.mkdir(parents=True); g = d / 'generated/ppu'; g.mkdir(parents=True); (d / 'tools/code/include').mkdir()
    (s / 'prepare.txt').write_text('run | 1 | nothing | nothing | from: nothing\nheaders | tools/code/include\nflags | -nologo -std:c++20 -O2 -GS- -X -w\ncode | generated/ppu/*.cpp | -arch:AVX2\ncode | tools/code/split/module.cpp | -arch:AVX2\nlink | -nologo -dll -entry:start -nodefaultlib -noimplib\n')
    (s / 'module.cpp').write_text('extern "C" int start(void*, unsigned, void*) { return 1; }\nextern "C" __declspec(dllexport) int tmx_game_code() { return 0; }\n'); first = '#define KNOWN 1\n' if lonely else ''
    (g / 'ppu_all.h').write_text(HEADER % ('#ifndef KNOWN\n#error alone\n#endif\n' if lonely else ''))
    for k in range(12): (g / f'ppu_{k:04}.cpp').write_text(first + f'#include "ppu_all.h"\nvoid f_{k}(Ppu& c) {{ c.r[3] = (unsigned)small_{k}((int)c.r[4]) + {k * 77}; }}\n')
    (g / 'ppu_look.cpp').write_text(first + 'enum { kBefore };\n#include "ppu_all.h"\nextern "C" __declspec(dllexport) int which() { __if_exists(kBefore) { return 1; } return 2; }\n')      # what stands before a header that was read already is passed over: no translated file has anything there
    (g / 'ppu_odd.cpp').write_text(first + 'enum { NEEDED = 5 };\n#include "ppu_all.h"\nextern "C" __declspec(dllexport) int odd() { return NEEDED; }\n')      # so this one does not go with it, and has to be compiled the old way
def which(dll):                                                        # in a process of its own, so that the file is free again
    r = subprocess.run([sys.executable, '-c', f'import ctypes; d = ctypes.CDLL({str(dll)!r}); print(d.which(), d.odd())'], capture_output=True, text=True); return r.stdout.strip() or r.stderr[-300:]
with tempfile.TemporaryDirectory() as T:
    T = Path(T); made = T / 'made'; shutil.copytree(K / 'template', T / 'game'); game_file.make(T / 'game', made)
    ui = ['-nologo', '-std:c++20', '-O1', '-EHsc', '-MT', '-w', '-DUNICODE', '-D_UNICODE', '-DNOMINMAX', '-D_CRT_SECURE_NO_WARNINGS', '-DTMX_INPUT_LAYER=1', '-DTMX_OVERLAY=1', f'-I{made}', *(f'-I{R / x}' for x in ('.', 'shared', 'src', 'third_party/imgui', '../runtime/src', '../third_party', 'third_party/sdl3/include'))]
    files = [R / 'tests/header_test.cpp', PREPARE, *(R / f'src/{n}.cpp' for n in ('sources', 'packages', 'options', 'raster', 'pointer')), *(R / f'shared/ui/{n}.cpp' for n in ('native_setup', 'menu_cursor')), *(R / f'third_party/imgui/{n}.cpp' for n in ('imgui', 'imgui_draw', 'imgui_tables', 'imgui_widgets')), K / 'runtime/src/game_file.cpp', made / 'game_text.cpp', T / 'chd.obj', T / 'libchdr.obj']
    for o, f in (('chd', R / 'src/chd.c'), ('libchdr', K / 'third_party/libchdr/all.c')): subprocess.run([str(where.CLANG_CL), '-nologo', '-c', '-O1', '-MT', '-w', '-D_CRT_SECURE_NO_WARNINGS', f'-I{K / "third_party"}', f'-I{R / "src"}', str(f), f'-Fo{T / o}.obj'], check=True)      # sources.cpp reads packed images with them
    (T / 'o').mkdir(); r = subprocess.run([str(where.CLANG_CL), *ui, *map(str, files), f'-Fo{T / "o"}/', f'-Fe{T / "t.exe"}', '-link', '-subsystem:console', '-entry:wmainCRTStartup', *'user32.lib gdi32.lib shell32.lib ole32.lib advapi32.lib dxgi.lib bcrypt.lib winhttp.lib'.split()], capture_output=True, text=True, cwd=R)
    if r.returncode: sys.exit('the test is not built: ' + (r.stdout + r.stderr)[-1500:])
    def step(d): r = subprocess.run([str(T / 't.exe'), str(d), str(Path(where.LLVM).parent)], capture_output=True, text=True); return r.stdout.strip()
    objects = {}
    for name, lonely in (('once', False), ('each', True)):
        d = T / name; d.mkdir(); installation(d, lonely); s = step(d); say(s == 'done', f'{name}: compiled: {s[:300]}'); o = d / 'build/code/obj'; objects[name] = {p.name: p.read_bytes()[:4] + p.read_bytes()[8:] for p in o.glob('*.obj')}; w = which(d / 'tmx_code.dll')      # objects: without the time at which they were made
        say(w == ('1 5' if lonely else '2 5'), ('a header that cannot be read once is read by every file' if lonely else 'the header is read once, and a file that does not go with it is compiled the old way') + f': {w}'); say(not (d / 'build/code/header').exists() and not list((d / 'build').rglob('*.pch')), 'nothing of it stays behind')
        before = {p: p.stat().st_mtime_ns for p in o.glob('*.obj')}; (d / 'tmx_code.dll').unlink(); s = step(d); say(s == 'done' and before == {p: p.stat().st_mtime_ns for p in o.glob('*.obj')}, 'a second time nothing is compiled again')
    same = [n for n in objects['once'] if n not in ('ppu_ppu_look.obj',) and objects['once'][n] == objects['each'].get(n)]; say(len(same) == 14, f'the objects are the same except their time: {len(same)} of 14')
print('all right' if not bad else f'{bad} bad'); sys.exit(bad != 0)
