"""An SPU program inside a system library whose table of sections ends in zeros keeps them: python tests/scan/library_test.py
The library is made up here (without a policy module, so the tool says at the end that something is missing). tools/scan/spu_library.py cuts the zeros behind a program away; those at the end of the table belong to it, and tools/spu/translate.py stops without them."""
import json, struct, subprocess, sys, tempfile
from pathlib import Path
K = Path(__file__).resolve().parents[2]; sys.path.insert(0, str(K / 'tools/spu'))
code = struct.pack('>I', 0x35000000) * 4; table = 0x80; n = 2; bad = 0           # bi $0
elf = bytearray(b'\x7fELF\1\2\1' + bytes(9) + struct.pack('>HHIIIIIHHHHHH', 2, 23, 1, 0x3000, 52, table, 0, 52, 32, 1, 40, n, 0) + struct.pack('>8I', 1, 0x60, 0x3000, 0x3000, len(code), len(code), 5, 16))
elf += bytes(0x60 - len(elf)) + code; elf += bytes(table - len(elf)) + bytes(40) + struct.pack('>10I', 1, 1, 6, 0x3000, 0x60, len(code), 0, 0, 0, 0)     # the last words of the last section are 0
for behind in (0, 256):                                                # at the end of the library, and with filling behind it
    with tempfile.TemporaryDirectory() as t:
        T = Path(t); m = bytes(elf) + bytes(behind); d = bytearray(0x1000); struct.pack_into('>Q', d, 96, len(m)); (T / 'made.elf').write_bytes(d + m)
        r = subprocess.run([sys.executable, '-B', K / 'tools/scan/spu_library.py', T / 'spu', 'made=2000000'], capture_output=True, text=True)
        b = next((p.read_bytes() for p in (T / 'spu').glob('*.elf')), b'')
        if b != elf: bad += 1; print(f'{behind} bytes of filling: {len(b)} bytes came out, {len(elf)} went in', r.stderr[-300:])
print(f'2 cases, {bad} wrong'); sys.exit(bad > 0)
