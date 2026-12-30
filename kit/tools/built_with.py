"""Were the game's own libraries (build/game/*.lib, build/spu/spu.lib) made with this kit's headers and from the code that lies in generated/? The runtime and the translated code share structures (tmx/spu.h, tmx/ppu.h).
When a kit is updated and only the runtime is built again, both are linked without a word, and the game reads fields that the old code never wrote: it stops in the middle of the runtime, and nothing points at the cause.
build_game.py and build_spu.py leave a note (made) beside their libraries; build_runtime.py and launcher/build.py developer ask (check). Building again costs little when nothing has changed: ninja looks at each file.
Ninja goes by the times of the files, and a header that was unpacked or copied may be new and carry an old time. So its content stands in the command as well (flag): another command is built again."""
import hashlib, os, re, sys
from pathlib import Path
def headers(include): return hashlib.sha1(b''.join(p.name.encode() + b'\0' + p.read_bytes().replace(b'\r\n', b'\n') + b'\0' for p in sorted((Path(include) / 'tmx').glob('*.h')))).hexdigest()
def flag(include): return '-DTMX_HEADERS=0x' + headers(include)[:8]
def note(lib): return Path(str(lib) + '.with.txt')
def made(lib, include): note(lib).write_text(headers(include) + '\n', newline='\n')
def stale(lib, include, code=None):                                    # what is wrong with this library, or ''. code: the folder of its sources
    lib = Path(lib)
    if not lib.exists(): return f'{lib.as_posix()} is not there'
    if not note(lib).exists(): return f'{lib.as_posix()}: nobody noted which headers it was made with'
    if note(lib).read_text().strip() != headers(include): return f'{lib.as_posix()} was made with other headers than those of this kit'
    if code and any(p.stat().st_mtime > lib.stat().st_mtime for p in Path(code).glob('*.cpp')): return f'{lib.as_posix()} is older than the code in {Path(code).as_posix()}'
    return ''
def unhooked(hooks, code):                                            # the functions of a hooks.txt that the translated code does not know as such, for the list grew after the translation. A game that takes one over is never called, and nothing else says so
    if not hooks: return []
    want = {int(w, 16) for l in Path(hooks).read_text('utf-8-sig').splitlines() if (w := l.split(';')[0].strip())}
    there = {int(x, 16) for p in Path(code).glob('*.cpp') for x in re.findall(rb'\{ tmx::Fn\* h = tmx::g_code\[\(0x([0-9A-F]+) - ', p.read_bytes())}
    return sorted(want - there)
def check(programs, include, root='.'):                               # ends the program if a library doesn't fit. TMX_GAME_OUT, TMX_SPU_OUT, TMX_GEN: as in the scripts that build them
    root = Path(root); game, spu, gen = (root / os.environ.get(k, d) for k, d in (('TMX_GAME_OUT', 'build/game'), ('TMX_SPU_OUT', 'build/spu'), ('TMX_GEN', 'generated/spu')))
    old = [w for w in [stale(game / f'{Path(p.code).name}.lib', include, root / p.code) for p in programs] + [stale(spu / 'spu.lib', include, gen)] if w]
    if old and os.environ.get('TMX_OLD_LIBS') != '1': sys.exit('\n'.join(old) + '\nfirst: tools/build_game.py and tools/build_spu.py (short when nothing has changed). TMX_OLD_LIBS=1: link them all the same')
