"""The search for SPU programs (tools/scan/spu_programs.py) on made-up executables: python tests/scan/spu_programs_test.py [spu_programs.py]        no game, a few seconds
0, 1 and 3 policy modules, ELF files, jobs, and everything that is not known: it must be found with its place, and nothing may stop because of it."""
import json, struct, subprocess, sys, tempfile
from pathlib import Path
TOOL = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'tools/scan/spu_programs.py'; bad = 0
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
W = lambda *x: struct.pack(f'>{len(x)}I', *x); RETURN = 0x35000000
ila = lambda t, x: 0x42000000 | x << 7 | t; lqa = lambda t, at: 0x30800000 | (at >> 2) << 7 | t; stqa = lambda t, at: 0x20800000 | (at >> 2) << 7 | t
def sign(n): return W(*(ila(2, 0x100 + 7 * n + k) for k in range(4)))
def module(n, words=60): return sign(n) + W(lqa(3, 0x1C0), lqa(4, 0x1D0), *[0x40200000] * words, RETURN)
def job(version=b'13', magic=0xA5A5A5A5, info=True, n=9):
    b = sign(n) + W(*[0x40200000] * 4, magic, 0, 0, 0) + b'JOBCRT Ver' + version + W(0x140, 0x100, 0, 0, 1, 2, 3, 4, 5); b += bytes(0x100 - len(b)) + W(RETURN) + bytes(12)
    return b + (b'%SPURS JOB INFO%' + bytes(16) if info else bytes(32))
def elf(name=b'made/up.elf', cut=False, place=0x3000, symbols=()):      # symbols: (address, type)
    body = sign(5) + W(RETURN); note = bytes(20) + name + b'\0'; names = b'\0.note.spu_name\0'; at = 0x80; n = at + len(body); s = n + len(note); y = s + len(names) + 3 & ~3; h = y + 16 * len(symbols)
    b = b'\x7fELF\1\2\1' + bytes(9) + struct.pack('>HHIIIIIHHHHHH', 2, 23, 1, 0x3000, 0x34, h, 0, 0x34, 32, 1, 40, 3 + bool(symbols), 2) + W(1, at, place, place, len(body), len(body), 5, 16)
    b += bytes(at - len(b)) + body + note + names; b += bytes(y - len(b)) + b''.join(W(0, a, 4) + bytes([0x10 | t, 0, 0, 1]) for a, t in symbols) + bytes(40) + W(1, 7, 0, 0, n, len(note), 0, 0, 1, 0) + W(0, 3, 0, 0, s, len(names), 0, 0, 1, 0) + (W(0, 2, 0, 0, y, 16 * len(symbols), 0, 0, 4, 16) if symbols else b'')
    return b[:28] + W(0x7FFFFF00) + b[32:0x60] if cut else b      # cut: its table lies outside of the file
def program(things, pointers=(), note=False):
    """things: bytes, each on a boundary of 128 behind the PPU's code. pointers: which of them the data names. Returns the file and where each thing stands"""
    code = 0x200; b = bytearray(0x400) + W(*[RETURN] * 0x40); b[code:code + 4] = b'\x4e\x80\x00\x20'; end = len(b)      # what looks like SPU returns inside the PPU's code is none
    at = []
    for x in things: b += bytes(-len(b) % 128); at.append(len(b)); b += x
    b += bytes(-len(b) % 128); mark = len(b)
    if note: b += bytes(0x40)
    first = len(b); b += bytes(-len(b) % 0x1000); second = len(b); b += W(*(0x10000 + at[k] for k in pointers), 0x12345678); two = len(b); sh = len(b) + 7 & ~7; b += bytes(sh - len(b)) + bytes(64) + struct.pack('>IIQQQQIIQQ', 0, 1, 6, 0x10000 + code, code, end - code, 0, 0, 4, 0)
    seg = [(1, 5, 0, 0x10000, 0, first, first, 0x10000), (1, 6, second, 0x900000, 0, two - second, two - second, 0x10000), (0x60000001, 4, mark if note else 0, 0x10000 + mark if note else 0, 0, 0x28 if note else 0, 0, 8)]
    b[:64] = b'\x7fELF\2\2\1' + bytes(9) + struct.pack('>HHIQQQIHHHHHH', 2, 21, 1, 0x900000, 64, sh, 0, 64, 56, len(seg), 64, 2, 0); b[64:64 + 56 * len(seg)] = b''.join(struct.pack('>IIQQQQQQ', *s) for s in seg)
    return bytes(b), at
def run(what, things, want, odd=(), pointers=(), note=False, sizes=None):
    d, at = program(things, pointers, note)
    with tempfile.TemporaryDirectory() as T:
        (Path(T) / 'x.elf').write_bytes(d); r = subprocess.run([sys.executable, '-I', '-B', str(TOOL), str(Path(T) / 'x.elf'), str(Path(T) / 'o')], capture_output=True, text=True); text = r.stdout + r.stderr
        if r.returncode: say(False, f'{what}: stopped: {text.strip()[-200:]}'); return
        j = json.loads((Path(T) / 'o/index.json').read_text()); got = [(p['kind'], p['file'], p['va']) for p in j['programs']]; files = all((Path(T) / 'o' / p['image']).read_bytes() == d[p['file']:p['file'] + p['size']] for p in j['programs'])
    expect = [(k, at[i], 0x10000 + at[i]) for k, i in want]; strange = [(u['file'], u['va']) for u in j.get('unknown', [])]; exp_odd = [(at[i], 0x10000 + at[i]) for i in odd]
    say(got == expect and files, f"{what}: {', '.join(k for k, _ in want) or 'no program'}" + ('' if got == expect else f'   but {got}'))
    say(strange == exp_odd and ('unknown' in j) == bool(odd) and all(f'file {x:08X}, address {y:08X}' in text for x, y in exp_odd), f'   {len(odd) or "nothing"} unknown, with the place' + ('' if strange == exp_odd else f'   but {strange}'))
    for i, size in (sizes or {}).items(): p = next((p for p in j['programs'] if p['file'] == at[i]), None); say(p and p['size'] == size, f'   the size of number {i} is {size:X}' + ('' if p and p['size'] == size else f"   but {p['size'] if p else 0:X}" if p else '   but it was not found'))
    return j, at
whole = lambda b: len(b) + (-len(b) % 128)
E, J, M = elf(), job(), module(1)
run('nothing at all', [], [])
run('no policy module', [E, J], [('elf', 0), ('job', 1)], sizes={0: len(E), 1: len(J)})
j, at = run('pieces for any place', [elf(b'effect.pic', place=0x80, symbols=[(0x90, 2), (0x88, 1), (0x80, 2), (0x90, 2)]), elf(b'effect.pic.elf', place=0x80, symbols=[(0x80, 2)]), elf(b'effect.pic'), J], [('elf', 0), ('elf', 1), ('elf', 2), ('job', 3)]); say([bool(p.get('anywhere')) for p in j['programs']] == [True, False, False, False], '   only one that is named .pic and linked for the very beginning'); say([p.get('entries') for p in j['programs']] == [[0x80, 0x90], None, None, None], '   and the functions of its own table are its entries')
j, at = run('plug-ins of a sound engine', [elf(b'PS3_dsp_made_Release/fmod_dsp_', place=0x80), elf(b'PS3_codec_up_Release/fmod_co', place=0x80), elf(b'PS3_dsp_made_Release/fmod_dsp_'), elf(b'PS3_whole_Release/made.elf', place=0x80)], [('elf', 0), ('elf', 1), ('elf', 2), ('elf', 3)]); say([bool(p.get('anywhere')) for p in j['programs']] == [True, True, False, False], '   movable by name and place, not by one of them')
run('one', [E, J, M], [('elf', 0), ('job', 1), ('policy', 2)], pointers=[2], note=True, sizes={2: whole(M)})
run('one without a pointer, a signature inside', [E, M, sign(8) + W(0, 0, 0, 0)], [('elf', 0), ('policy', 1)], sizes={1: whole(M) + 128})
run('three, only one behind the ELF file', [M, E, module(2, 90), module(3)], [('policy', 0), ('elf', 1), ('policy', 2), ('policy', 3)], pointers=[0, 2, 3], sizes={0: whole(M), 2: whole(module(2, 90))})
raw = sign(4) + W(0x9D0, 0xE40, 0, 0x40, *[0x40200000] * 30, RETURN); half = sign(6) + W(lqa(3, 0x1C0), stqa(4, 0x1D0), RETURN)
run('raw images of another kind', [raw, M, half], [('policy', 1)], odd=[0, 2], pointers=[0, 1, 2])
run('jobs of both known headers', [J, job(b'14')], [('job', 0), ('job', 1)], sizes={1: len(J)})
def spoken(version=b'12'): b = bytearray(job(version, n=8, info=False)[:0x110]); b[0x3C:0x40] = W(0x200); b[0x90:0xA0] = b'%SPURS JOB INFO%'; return bytes(b) + bytes(0x100) + b'%SPURS JOB INFO%' + W(0x100, 0x40, 0xFFFFFFFF, 0xFFFFFFFF)      # the words of the info block stand in its data too
j, at = run('jobs with the words of the info block in their data', [spoken(), J, spoken(b'14')], [('job', 0), ('job', 1), ('job', 2)], sizes={0: 0x230, 1: len(J), 2: 0x230}); say([p['info'][:2] for p in j['programs'] if p['size'] == 0x230] == [[0x100, 0x40]] * 2, '   the info block is the one behind the length')
run('jobs of another kind', [job(b'15'), J, job(magic=1), job(info=False), E], [('job', 1), ('elf', 4)], odd=[0, 2, 3])
# jobs of an early SDK, without a header: by their first words; a pointer with the length behind it gives the size only (program() puts the next pointer or 12345678 there, so the length is written afterwards)
NEXT = [0x4400A850, 0x32000080] * 2; OVER = [*NEXT[:3], 0x32000B80, *[0xA5A5A5A5] * 22]; PLAIN = [0x24FF4081, 0x1CF40081, 0x1C0C0081, 0x32000080]      # a branch to the next instruction, one over a filling, and an image that is no job, though its fourth word is such a branch
early = lambda n, start=NEXT, empty=0: sign(n) + W(*start, *[0x40200000] * (27 - len(start)), RETURN) + bytes(empty)
run('early jobs by their first words, both forms', [E, early(3), M, early(4), early(5, OVER)], [('elf', 0), ('job', 1), ('policy', 2), ('job', 3), ('job', 4)], pointers=[2], sizes={1: 0x80, 3: 0x80, 4: 0x80})
run('one that begins otherwise, without a length', [early(3, PLAIN), M], [('policy', 1)], odd=[0], pointers=[0, 1])
to = lambda word: [*NEXT[:3], word]; br = lambda words: 0x32000000 | (words & 0xFFFF) << 7
run('the last branch goes to the last word', [early(3, to(br(24)))], [('job', 0)])
run('it leaves the image, goes back, stays, or is another instruction', [early(3, to(br(25))), early(4, to(br(-1))), early(5, to(br(0))), early(6, to(0x33000080)), early(7, [0x4400A850, 0x32000100, *NEXT[2:]])], [], odd=[0, 1, 2, 3, 4])
run('   nor back, in an image of more than local store', [early(3, to(br(-1))) + bytes([7]) * 0x50000], [], odd=[0])
def lengths(what, size, want, start=NEXT, told=0):
    d, at = program([early(3, start, 0x380), M], [0]); k = d.index(W(0x10000 + at[0], 0x12345678)); d = d[:k + 4] + W(size) + d[k + 8:]
    with tempfile.TemporaryDirectory() as T:
        (Path(T) / 'x.elf').write_bytes(d); text = subprocess.run([sys.executable, '-I', '-B', str(TOOL), str(Path(T) / 'x.elf'), str(Path(T) / 'o')], capture_output=True, text=True).stdout; j = json.loads((Path(T) / 'o/index.json').read_text())
        say([(p['size'], p['header'][1]) for p in j['programs'] if p['kind'] == 'job'] == want and [u.get('length') for u in j.get('unknown', [])] == ([] if want else [told]) and ('with the length' in text) == bool(told) and (not told or f'with the length {told:X} behind it' in text), what)
lengths('an early job by its length, empty memory at its end', 0x400, [(0x400, 0x80)]); lengths('   the other form too', 0x400, [(0x400, 0x80)], OVER)
for size, how in (0x500, 'too long'), (0x100, 'far too short'), (0x3F8, 'odd'): lengths(f'   a length that is {how} is none: up to the last word that is not zero', size, [(0x80, 0x80)])
lengths('a pointer with a length makes no job: unknown, and the length is told', 0x400, [], PLAIN, 0x400); lengths('   one that is too long is not told', 0x500, [], PLAIN)
# jobs between the early form and the one with JOBCRT
def middle(n, filler=0xA5A5A5A5, code=0x90, tail=0x20, text=True, info=True):
    b = sign(n) + W(0x4400A850, 0x32000080, 0x4400A850, 0x32000B80, *[filler] * 4) + W(*[0x40200000] * 23, RETURN); b += (b'%SPURS JOB INFO%' + bytes(16)) if text else b''
    return b + (b'%SPURS JOB INFO%' + W(code, tail, *[0xFFFFFFFF] * 4) if info else b'')
j, at = run('jobs with the filler but without JOBCRT', [E, middle(1), M, middle(2, text=False)], [('elf', 0), ('job', 1), ('policy', 2), ('job', 3)], pointers=[2])
say([(p['size'], p['header'][1]) for p in j['programs'] if p['kind'] == 'job'] == [(0xE0, 0x90), (0xC0, 0x90)], '   up to the last info block, code up to where it says')
j, at = run('   with an info block that makes no sense, or none, they are early jobs by their first words', [middle(1, code=0x4000), middle(2, tail=0x21), middle(3, code=0x92), middle(4, filler=0xA5A5A5A4), middle(5, text=False, info=False), M], [('job', 0), ('job', 1), ('job', 2), ('job', 3), ('job', 4), ('policy', 5)], pointers=[5])
say([p['header'][1] for p in j['programs'] if p['kind'] == 'job'][:1] != [0x90], '   and the code goes up to the last word')
run('an ELF file that is not whole', [J, elf(cut=True)], [('job', 0)], odd=[1])
j, at = run('a return in the open', [E, bytes(64) + W(RETURN) + bytes(60), J], [('elf', 0), ('job', 2)]); say([(g['first'], g['count']) for g in j['returns_outside']] == [(at[1] + 64, 1)], '   listed with its place, and none out of the PPU code')
# modules: a header with the entry, the end and the place in local store
def by_manager(at=0x4000, entry=0x40, n=12, mark=0xC0DEC0DE): b = sign(7) + W(entry, 0x30 + 4 * n + 16, 0x100, 0x40, mark, 4, at, 4) + W(*[0x40200000] * (n - 1), RETURN); return b + bytes(-len(b) % 16)
def by_hand(text=0x90, entry=0x90, n=12): b = sign(9) + W(entry, text + 4 * n + 16, 0x100, text, 0, 0, 0xDEADDEAD, 0xDEADDEAD) + W(*[0x40200000] * (n - 1), RETURN); return b + bytes(-len(b) % 16)
j, at = run('modules of both forms, between others', [E, by_manager(), M, by_hand(), by_manager(0x7000, 0x34)], [('elf', 0), ('module', 1), ('policy', 2), ('module', 3), ('module', 4)], pointers=[1, 2, 3], sizes={1: len(by_manager()), 3: len(by_hand()), 4: len(by_manager())})
say([(p['entry'], p['loads'][0]['at']) for p in j['programs'] if p['kind'] == 'module'] == [(0x4040, 0x4000), (0x90, 0x60), (0x7034, 0x7000)], '   entry and place in local store')
with tempfile.TemporaryDirectory() as T:                                # one that stands on a boundary of 64 only
    d, at = program([M, bytes(64) + by_manager(), E]); (Path(T) / 'x.elf').write_bytes(d); subprocess.run([sys.executable, '-I', '-B', str(TOOL), str(Path(T) / 'x.elf'), str(Path(T) / 'o')], capture_output=True); p = json.loads((Path(T) / 'o/index.json').read_text())['programs']; say([(x['kind'], x['file']) for x in p] == [('policy', at[0]), ('module', at[1] + 64), ('elf', at[2])], 'a module on a boundary of 64 only')
def bare(x): return W(0xA2E622A1, 0x39882900, 0x979E54F, 0xA2E622A1) + x[16:]
run('modules by hand without a signature', [E, bare(by_hand()), M, bare(by_hand(0x230, 0x6A0, 0x140)), W(1, 2, 3, 4) + by_hand()[16:]], [('elf', 0), ('module', 1), ('policy', 2), ('module', 3)], pointers=[1, 2], sizes={1: len(by_hand())})
def endless(n=12): b = sign(9) + W(0x90, 0, 0, 0x90, 0, 0, 0xDEADDEAD, 0xDEADDEAD) + W(*[0x40200000] * (n - 1), RETURN); return b + bytes(-len(b) % 16)
run('a module that says no length, with much behind it', [M, endless(), bytes(range(1, 65)) * 2, bytes([7]) * 0x50000], [('policy', 0), ('module', 1)], pointers=[0, 1, 2, 3], sizes={1: len(endless())})
run('modules whose header makes no sense', [by_manager(at=0x3FFF0), by_manager(entry=0x1000), by_manager(entry=0x42), by_hand(text=0x91, entry=0x91), by_manager(mark=0xC0DEC0DF), M], [('policy', 5)], odd=[0, 1, 2, 3, 4], pointers=[0, 5])
start = lambda n: sign(n) + W(lqa(1, 0xCC8), 0x1C080082, 0x40800005, 0x24000082, 0x24004085, *[0x40200000] * 8, RETURN); plain = sign(3) + W(lqa(1, 0xCC8), 0x1C080082, 0x40800005, 0x24000083, RETURN)
run('policy modules by the way they begin', [start(1), M, start(2), plain], [('policy', 0), ('policy', 1), ('policy', 2)], odd=[3], pointers=[0, 1, 2, 3])
# jobs of EA's job manager (mark 55011055): whole images for 80. Some have lists of functions that are only reached through pointers, others a name in the same place
PAIRS = W(0x11111111, 0x280, 0x22222222, 0x290, 0xFFFFFFFF, 0x288, 0, 0); NAME = b'a made-up job\0\0\0' + W(0x22222222, 0x280, 0, 0)      # the second pair of the name would be a place in the image
def managed(head=PAIRS, mark=0x55011055, n=0x300, empty=0x140, room=0, sort=0x80000080, off=0):
    entry = 0x30 + len(head); b = bytearray(W(*[0x40200000] * (n // 4))); b[n - 0x40:n - 0x3C] = W(RETURN); b[n - 0x20:] = bytes(0x20); b[:entry] = sign(2) + W(entry + off, n + room, empty, sort, 0x80 + n - 0x20, 0x10, 0, mark) + head
    b[0x200:0x21C] = W(0xE0, 0x110, 0x12345679, 0, 0x120, 0xE0, 0); return bytes(b)
j, at = run("jobs of EA's job manager", [E, managed(), M, managed(b''), managed(NAME), managed(PAIRS[:16])], [('elf', 0), ('module', 1), ('policy', 2), ('module', 3), ('module', 4), ('module', 5)], pointers=[1, 2, 3, 4, 5]); a, b, c, e = ([p for p in j['programs'] if p['kind'] == 'module'] + [{}] * 4)[:4]
say([p.get('entry') for p in (a, b, c, e)] == [0xD0, 0xB0, 0xD0, 0xC0] and a['size'] == 0x300 and a['loads'] == [dict(at=0x80, file=0, bytes=0x300, memory=0x440, code=True)] and a.get('anywhere') is False, '   entry, place and memory')
say(a.get('entries') == e.get('entries') == [0xE0, 0x110, 0x120], '   the functions of its lists, which end with FFFFFFFF or at the entry'); say(b.get('entries') == c.get('entries') == [], '   none where there are no lists, and a name is not taken for one')
run('   not without the mark or 80000080, longer than there is room, with more memory than there is, or with an entry between two instructions', [managed(mark=0x55011054), managed(room=0x8000), managed(empty=0x3FF00), managed(sort=0x80000000), managed(off=2), M], [('policy', 5)], odd=[0, 1, 2, 3, 4], pointers=[0, 1, 2, 3, 4, 5])
# jobs of a game's own scheduler: no header, the start code names the ends of the image and of its empty memory. Two of them read 1C0 and 1D0 like a policy module
def placed(at=0x4000, n=0x300, tail=0x10, empty=0x140, go=(0x24FF80D1, 0x40800004, 0x24FFC0D0), low=False, off=0):
    b = sign(3) + W(ila(6, at + n + empty), 0x1203828C, ila(5, at + n + off), *go) + (W(lqa(3, 0x1C0), lqa(4, 0x1D0)) if low else b''); b += W(*[0x40200000] * ((n - tail - len(b)) // 4 - 1), RETURN); return b + bytes(tail)
j, at = run('jobs with their ends in the start code', [E, placed(), M, placed(low=True), placed(0x7000, 0x310, 0), placed(n=0x2F0, empty=0)], [('elf', 0), ('module', 1), ('policy', 2), ('module', 3), ('module', 4), ('module', 5)], pointers=[1, 2, 3], sizes={1: 0x300, 3: 0x300, 4: 0x310, 5: 0x2F0})
say([(p['entry'], p['loads']) for p in j['programs'] if p['kind'] == 'module'] == [(a, [dict(at=a, file=0, bytes=n, memory=m, code=True)]) for a, n, m in ((0x4000, 0x300, 0x440), (0x4000, 0x300, 0x440), (0x7000, 0x310, 0x450), (0x4000, 0x2F0, 0x2F0))], '   entry, place and memory')
run('   not with another start, with room for two places, with a place between two, or with more memory than there is', [placed(go=(0x24FF80D1, 0x40800004, 0x24FFC0D1)), placed(tail=0x90), placed(off=0x20), placed(empty=0x3D000), M], [('policy', 4)], odd=[0, 1, 2, 3], pointers=[0, 1, 2, 3, 4])
# images of Sony's WWS job manager: eight halfwords behind the signature. One form runs anywhere, the other at 100
def wws(text=0x180, size=0x200, again=None, empty=0, entry=0x20, more=None, mark=0x8000, memory=None):
    again = size if again is None else again; memory = size + empty if memory is None else memory; more = text // 4 + 1 if more is None else more
    b = sign(4) + struct.pack('>8H', text // 4, memory // 4, size // 4, again // 4, empty // 4, entry // 4, more, mark); return b + W(*[0x40200000] * ((size - 0x30) // 4 - 1), RETURN) + b'made up data ok\0'
def fixed(at=0x100, size=0x210, again=0x380, empty=0x5000, entry=0x1A0, memory=None, mark=0): return wws(at, size, again, empty, entry, 0x800, mark, again + empty - at if memory is None else memory)
j, at = run('images of the WWS job manager, no pointer to them', [E, wws(), M, wws(empty=0x5100, entry=0x30), fixed(), wws(0, more=0, mark=0)], [('elf', 0), ('module', 1), ('policy', 2), ('module', 3), ('module', 4), ('module', 5)], pointers=[2], sizes={1: 0x200, 3: 0x200, 4: 0x210, 5: 0x200})
say([(p['entry'], p['anywhere'], p['loads']) for p in j['programs'] if p['kind'] == 'module'] == [(e, not a, [dict(at=a, file=0, bytes=n, memory=m, code=True)]) for e, a, n, m in ((0x20, 0, 0x200, 0x200), (0x30, 0, 0x200, 0x5300), (0x1A0, 0x100, 0x210, 0x5280), (0x20, 0, 0x200, 0x200))], '   entry, place, memory, and which of them run anywhere')
wrong = [wws(more=0x62), wws(mark=0x4000), wws(again=0x280), wws(memory=0x204), wws(entry=0x1C), wws(entry=0x180), wws(text=0x280), wws(size=0x210), wws(0, more=1, mark=0), wws(size=0x8000)[:0x200]]
run('   not when its numbers do not fit each other', [*wrong, M], [('policy', len(wrong))], odd=range(len(wrong)), pointers=[len(wrong)])
wrong = [fixed(at=0x200), fixed(again=0x300), fixed(memory=0x5284), fixed(entry=0x11C), fixed(entry=0x310), fixed(empty=0x3FD00), fixed(mark=1)]
run('   nor the other form', [*wrong, M], [('policy', len(wrong))], odd=range(len(wrong)), pointers=[len(wrong)])
with tempfile.TemporaryDirectory() as T:
    (Path(T) / 'x').write_bytes(b'SCE\0' + bytes(200)); r = subprocess.run([sys.executable, '-I', '-B', str(TOOL), str(Path(T) / 'x'), str(Path(T) / 'o')], capture_output=True, text=True); say(r.returncode != 0 and 'encrypted' in r.stderr and not (Path(T) / 'o').exists(), 'an encrypted file is refused')
print('all right' if not bad else f'{bad} bad'); sys.exit(bad != 0)
