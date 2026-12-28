"""Were the game's own libraries (build/game/*.lib, build/spu/spu.lib) made with this kit's headers and from the code that lies in generated/? The runtime and the translated code share structures (tmx/spu.h, tmx/ppu.h).
When a kit is updated and only the runtime is built again, both are linked without a word, and the game reads fields that the old code never wrote: it stops in the middle of the runtime, and nothing points at the cause.
build_game.py and build_spu.py leave a note (made) beside their libraries, build_runtime.py asks (stale). Building again costs little when nothing has changed: ninja looks at each file."""
import hashlib
from pathlib import Path
def headers(include): return hashlib.sha1(b''.join(p.name.encode() + b'\0' + p.read_bytes().replace(b'\r\n', b'\n') + b'\0' for p in sorted((Path(include) / 'tmx').glob('*.h')))).hexdigest()
def note(lib): return Path(str(lib) + '.with.txt')
def made(lib, include): note(lib).write_text(headers(include) + '\n', newline='\n')
def stale(lib, include, code=None):                                    # what is wrong with this library, or ''. code: the folder of its sources
    lib = Path(lib)
    if not lib.exists(): return f'{lib.as_posix()} is not there'
    if not note(lib).exists(): return f'{lib.as_posix()}: nobody noted which headers it was made with'
    if note(lib).read_text().strip() != headers(include): return f'{lib.as_posix()} was made with other headers than those of this kit'
    if code and any(p.stat().st_mtime > lib.stat().st_mtime for p in Path(code).glob('*.cpp')): return f'{lib.as_posix()} is older than the code in {Path(code).as_posix()}'
    return ''
