"""Extracts every SPU program of an EBOOT: python -I tools/scan/spu_programs.py exe/game/EBOOT.elf exe/game/spu [--images LIST]

Four kinds are known and translated: ELF files, SPURS jobs (raw images with a JOBCRT header at +0x30 and an info block at the end; those of an early SDK have neither, see old_job, and later ones only a part, see middle_job), SPURS policy modules (raw images for address 0xA00;
there may be none, one or several) and modules (raw images with a header that says for which place of local store they are linked, or that they run anywhere). Writes the images and index.json.

What looks like an SPU program and is none of these is listed with its place, on the screen and in index.json under "unknown": it is NOT translated, somebody has to look at it. These are
images with the signature of the SPU's compiler (four `ila $2`) in the open, jobs with another header, and ELF files that are not whole. Under "returns_outside" stands where SPU returns (bi $0)
lie outside of all that: mostly numbers that happen to look like one, but a program without a signature would show up there.

LIST: raw images without a header, for example the jobs of a game's own scheduler. Nothing in them says where they belong, so somebody has to read that in the code that loads them. A line:
  ADDRESS BYTES SHA-1 module|policy|job PLACE ENTRY ; why        hexadecimal; ADDRESS: in the program; PLACE and ENTRY: in local store
job: a SPURS job without a JOBCRT header, position independent (the jobs of a sound engine that has its own start code are like this). SPURS puts it wherever there is room, so PLACE and ENTRY are both 0.
An image that is not the one that the line was written for, or one that overlaps another program, stops everything."""
import hashlib, json, re, struct, sys
from pathlib import Path
d = open(sys.argv[1], 'rb').read(); out = Path(sys.argv[2]); W = lambda o: struct.unpack_from('>I', d, o)[0]
if d[:6] != b'\x7fELF\2\2' or struct.unpack_from('>H', d, 18)[0] != 21: sys.exit(f'{sys.argv[1]} is not a PPC64 ELF (still encrypted?)')
po, so = struct.unpack_from('>QQ', d, 32); seg = [struct.unpack_from('>IIQQQQQQ', d, po + 56 * i) for i in range(struct.unpack_from('>H', d, 56)[0])]
load = [s for s in seg if s[0] == 1 and s[5]]                                   # type, flags, place in the file, address, -, bytes in the file
sections = [struct.unpack_from('>IIQQQQIIQQ', d, so + 64 * i) for i in range(struct.unpack_from('>H', d, 60)[0])]; code = [(s[4], s[4] + s[5]) for s in sections if s[1] == 1 and s[2] & 4 and s[5]]      # the PPU's code
if not code: sys.exit(f'{sys.argv[1]} has no sections with code')
def segment(o): return next((s for s in load if s[2] <= o < s[2] + s[5]), None)
def va(o): s = segment(o); return s and s[3] + o - s[2]
text = {s[2]: max([b for a, b in code if s[2] <= a < s[2] + s[5]], default=s[2]) for s in load}      # by segment: where the PPU's code ends, everything behind it is data
data = [o for s in load for o in range(text[s[2]] + 3 & ~3, s[2] + s[5] - 3, 4)]
progs = []; unknown = []
def odd(o, size, what, **more): unknown.append(dict(file=o, va=va(o), size=size, what=what, **more))

# ---- ELF files
for m in re.finditer(rb'\x7fELF\x01\x02\x01', d):
    o = m.start()
    if o + 52 > len(d) or struct.unpack_from('>H', d, o + 18)[0] != 23: continue
    h = struct.unpack_from('>HHIIIIIHHHHHH', d, o + 16)
    try:
        ph = [struct.unpack_from('>8I', d, o + h[4] + 32 * i) for i in range(h[9])]; sh = [struct.unpack_from('>10I', d, o + h[5] + 40 * i) for i in range(h[11])]
        end = max([p[1] + p[4] for p in ph] + [h[5] + 40 * h[11], h[4] + 32 * h[9]] + [s[4] + s[5] for s in sh if s[1] != 8]); name = ''
        if not ph or o + end > len(d): raise struct.error
    except struct.error: odd(o, 52, 'an ELF file that is not whole'); continue
    if sh:
        st = sh[h[12]]
        for s in sh:
            if d[o + st[4] + s[0]:o + st[4] + s[0] + 14] == b'.note.spu_name': name = d[o + s[4] + 20:o + s[4] + s[5]].split(b'\0')[0].decode()
    progs.append(dict(kind='elf', file=o, va=va(o), size=end, entry=h[3], name=name, loads=[dict(at=p[2], file=p[1], bytes=p[4], memory=p[5], code=bool(p[6] & 1)) for p in ph if p[0] == 1]))
    # A name that ends in .pic, linked for the very beginning: a piece that other SPU code puts wherever it has room (the effects of Sony's sound library are built like this). The functions that its own table names are entries
    if name.endswith('.pic') and min((x['at'] for x in progs[-1]['loads']), default=0x40000) < 0x200:
        progs[-1].update(anywhere=True, entries=sorted({W(o + s[4] + 16 * i + 4) for s in sh if s[1] == 2 for i in range(s[5] // 16) if d[o + s[4] + 16 * i + 12] & 15 == 2}))
    # The plug-ins of the sound engine FMOD Ex (effects and decoders) are such pieces too, under names of another form. Their functions are found by following the code from the entry. The place alone says nothing: whole programs are linked for 80 as well
    elif re.match(r'PS3_(dsp|codec)_\w', name) and min((x['at'] for x in progs[-1]['loads']), default=0x40000) < 0x200: progs[-1].update(anywhere=True)
# ---- images that the game's list describes
listed = []
if '--images' in sys.argv:
    for n, line in enumerate(open(sys.argv[sys.argv.index('--images') + 1], encoding='utf8'), 1):
        if not (line := line.split(';')[0].split()): continue
        try: at, size, sha, kind, place, entry = int(line[0], 16), int(line[1], 16), line[2].lower(), line[3], int(line[4], 16), int(line[5], 16); right = len(line) == 6
        except (ValueError, IndexError): right = False
        if not right or kind not in ('module', 'policy', 'job') or kind in ('policy', 'job') and place != entry or kind == 'policy' and place != 0xA00 or kind == 'job' and (place or at % 128 or size % 16) or place % 16 or entry % 4 or not 0 <= place <= entry < place + size or place + size > 0x40000: sys.exit(f'images, line {n}: this makes no sense')
        o = next((at - s[3] + s[2] for s in load if s[3] <= at and at + size <= s[3] + s[5]), None)
        if o is None or hashlib.sha1(d[o:o + size]).hexdigest() != sha: sys.exit(f'images, line {n}: at {at:X} does not stand the image that this line was written for')
        progs.append(dict(kind=kind, file=o, va=at, size=size, **(dict(entry=entry, loads=[dict(at=place, file=0, bytes=size, memory=size, code=True)]) if kind == 'module' else dict(header=[size, size] + [0] * 7, info=[0] * 8) if kind == 'job' else {}))); listed.append((n, progs[-1]))
# ---- jobs
inside = lambda o: any(p['file'] <= o < p['file'] + p['size'] for p in progs)
for m in re.finditer(rb'JOBCRT Ver(\d+)', d):
    o = m.start() - 0x30; i = d.find(b'%SPURS JOB INFO%', o); there = o + W(o + 0x3C) + 16 if o >= 0 and m.end() + 4 <= len(d) else -1; i = there if d[there:there + 16] == b'%SPURS JOB INFO%' else i      # the info block stands 16 bytes behind the length that the header tells; the same words can stand in the job's own data as well (seen with Ver12)
    following = d.find(b'JOBCRT Ver', m.end())
    while following >= 0 and not d[following + 10:following + 11].isdigit(): following = d.find(b'JOBCRT Ver', following + 1)      # the bare words are a text of the header's owner
    why = f'a job with the header {m[0].decode()}, only Ver12, Ver13 and Ver14 are known' if m[1] not in (b'12', b'13', b'14') else 'a job whose header looks different' if o < 0 or W(o + 0x20) != 0xA5A5A5A5 else 'a job without an info block' if i < 0 or 0 <= following < i else ''
    if why: odd(max(o, 0), 0x60, why); continue
    progs.append(dict(kind='job', file=o, va=va(o), size=i + 0x20 - o, header=[W(o + 0x3C + 4 * k) for k in range(9)], info=[W(i + 16 + 4 * k) for k in range(8)]))
# ---- raw images with a signature. A policy module works with what the SPURS kernel keeps at 1C0 and 1D0: all of Sony's own do, and no job does
signed = [m.start() for m in re.finditer(rb'(?s)(?=(?:[\x42\x43]..[\x02\x82]){4})', d) if not m.start() % 16 and all(W(m.start() + 4 * k) & 0xFE00007F == 0x42000002 for k in range(4))]
# Some modules that are loaded by hand (DEADDEAD twice at +28, see below) have other words in place of the signature, the first equal to the fourth: they are known by the header alone
for m in re.finditer(rb'(?=(?:\xde\xad){4})', d):
    o = m.start() - 0x28
    if o >= 0 and o % 128 == 0 and W(o) == W(o + 12) and o not in signed and W(o + 0x1C) % 16 == W(o + 0x10) % 4 == 0 and 48 <= W(o + 0x1C) <= W(o + 0x10) < 0x40000: signed.append(o)
signed = sorted(o for o in signed if not inside(o) and segment(o) and o >= text[segment(o)[2]] and all(u['file'] != o for u in unknown))
address = {}                                                                   # who points where
wanted = {va(o) for o in signed}
for o in data:
    if W(o) in wanted: address.setdefault(W(o), []).append(o)
notes = [s[2] for s in seg if s[0] == 0x60000001 and s[5]]
def until(o, starts): s = segment(o); return min([s[2] + s[5]] + [x for x in (*starts, *notes, *(p['file'] for p in progs)) if x > o])      # up to the next thing
# A module: a raw image with a header behind its signature, linked for one place of local store. Two forms are known; both have the entry at +10, the end of what is loaded at +14 (where its empty memory begins) and the size of
# that at +18. The mark C0DEC0DE at +20: +10 and +14 count from the image, +28 is where the image goes (a module that a job manager on the SPU loads). DEADDEAD twice at +28: all of them are places in local store, and +1C is
# that of the text at +30 (loaded by hand, for example into a raw SPU). The length: the word behind a pointer to the image, if it fits; else up to +14 or the next thing, without the zeros at the end
# (A policy module is also known by its first words: lqa $1; ai $2,$1,32; il $5,0; stqd $2,0($1). Some small ones read only one of the two places below)
# A third form, the jobs of EA's job manager: the mark 55011055 at +2C, 80000080 at +1C. Its SPU program copies every image whole to 80 and calls 80 + (+10); +14 is the length, +18 the empty memory behind it, +20 and +24
# are place and size of the data that is read again when the same job runs twice. What stands between +30 and the entry differs from game to game. In one form it is pairs { hash of a name, place of a list of functions }, up to
# the entry or to FFFFFFFF: these functions are only reached through pointers. In another it is a readable name, and there are no lists. So it counts as pairs only when every place in them lies in the image, behind the entry
def job_of_a_manager(o, end, h):
    at, stop = 0x80, h[1]; I = lambda a: W(o + a - at); lists = []; entries = set()
    if not 0x30 <= h[0] < stop <= end - o or h[0] % 4 or at + stop + h[2] > 0x40000: return None
    for a in range(0x30, h[0] - 7, 8):
        if W(o + a) == 0xFFFFFFFF: break
        lists.append(W(o + a + 4))
    if all(a % 4 == 0 and at + h[0] <= a < at + stop for a in lists):
        for a in lists:
            while a + 4 <= at + stop and not I(a) % 4 and at + h[0] <= I(a) < at + stop: entries.add(I(a)); a += 4
    return dict(kind='module', file=o, va=va(o), size=stop, entry=at + h[0], entries=sorted(entries), anywhere=False, loads=[dict(at=at, file=0, bytes=stop, memory=stop + h[2], code=True)])
def module(o, end):
    h = [W(o + 16 + 4 * k) for k in range(8)] if o + 48 <= end else None
    if h and h[4] == 0xC0DEC0DE: at, entry, stop = h[6], h[6] + h[0], h[1]
    elif h and h[6] == h[7] == 0xDEADDEAD: at, entry, stop = h[3] - 0x30, h[0], h[1] - (h[3] - 0x30)
    elif h and h[3] == 0x80000080 and h[7] == 0x55011055: return job_of_a_manager(o, end, h)
    else: return None
    room = end - o; size = next((s for a in address.get(va(o), []) if a + 8 <= len(d) for s in [W(a + 4)] if 0 <= room - s < 0x100 and s % 16 == 0 and s >= 48), 0)
    if not size and stop <= 48 and at + room > 0x40000: room = min([W(a) - va(o) for a in data if 48 < W(a) - va(o) < room] + [room])      # nothing says how long it is, and up to the next program is more than local store: up to the next thing that something points to
    if not size: size = min(room, stop) if stop > 48 else room; size = max(48, len(d[o:o + size].rstrip(b'\0')) + 15 & ~15)
    if at % 16 or entry % 4 or not at <= entry < at + size or at + size > 0x40000: return None      # no place or entry that makes sense: listed as unknown
    return dict(kind='module', file=o, va=va(o), size=size, entry=entry, loads=[dict(at=at, file=0, bytes=size, memory=size, code=True)])
# A job of an early SDK (seen in a program for system software 1.93): raw, linked for no place, begins at its first byte like the later ones, but without their header. Known by the four words behind the signature:
# xori $80,$80,2; a branch to the next instruction; the same xori; and a branch forward, to the next instruction too or over what stands before the job's beginning, a filling of A5A5A5A5
# or functions (both forms stand in one program). A pointer with a length behind it is not enough: plug-ins and other images that are linked for a fixed place (3000, 4000) are named in the same way, and as jobs they would be
# translated for the wrong place. It only gives the size, in bytes and a multiple of 16, with the empty memory at the end. Without it the job goes up to the last word that is not zero. Code and data are not told apart: header[1], up to where there may be code, is the last word that is not zero
def length(o, end): return next((s for a in address.get(va(o), []) if a + 8 <= len(d) for s in [W(a + 4)] if 0 <= end - o - s < 0x100 and s % 16 == 0 and s >= 48), 0)
def old_job(o, end):
    if o % 128 or o + 32 > end or [W(o + 16 + 4 * k) for k in range(3)] != [0x4400A850, 0x32000080, 0x4400A850]: return None
    used = len(d[o:end].rstrip(b'\0')) + 3 & ~3; size = length(o, end) or used + 15 & ~15; b = W(o + 28); far = b >> 7 & 0xFFFF
    if b >> 23 != 0x64 or not 0 < far < 0x8000 or 28 + 4 * far >= size: return None      # br: its distance counts in words from itself, 8000 and more go back
    return dict(kind='job', file=o, va=va(o), size=size, header=[size, min(used, size)] + [0] * 7, info=[0] * 8)
# A job of the SDK between those two (seen in a program for system software 2.76): the filler A5A5A5A5 four times at +20, but no JOBCRT behind it, and the last branch of the start goes over a function that stands at +30. The last info block ends
# the image 28h bytes behind its beginning (a text inside the job has the same words); its first word is where the code ends, the next is 20h. The size is rounded up to 16, as a job's descriptor counts it
def middle_job(o, end):
    if o % 128 or o + 0x80 > end or [W(o + 16 + 4 * k) for k in range(3)] != [0x4400A850, 0x32000080, 0x4400A850] or W(o + 28) >> 23 != 0x64 or [W(o + 32 + 4 * k) for k in range(4)] != [0xA5A5A5A5] * 4: return None
    i = d.rfind(b'%SPURS JOB INFO%', o, end); size = i + 0x28 - o
    if i < 0 or i + 0x28 > end or W(i + 16) & 3 or not 0x30 <= W(i + 16) <= i - o or W(i + 20) != 0x20 or any(d[i + 0x28:end].strip(b'\0')): return None
    return dict(kind='job', file=o, va=va(o), size=size + 15 & ~15, header=[size + 15 & ~15, W(i + 16)] + [0] * 7, info=[W(i + 16 + 4 * k) for k in range(6)] + [0] * 2)
# A job of a game's own scheduler, linked for one place, without a header (seen with 4000). Its start code says where it ends: behind the signature stand ila $6, the end of its empty memory; a branch hint; and ila $5, the end of
# what is loaded, then stqd $81,-2($1) with what belongs to it. It begins at a multiple of 128, so the place is that end minus the length, and the length lies between the last byte that is not zero and the next thing: it counts
# only when exactly one place fits. It has to be asked before the policy modules: such an image can be long enough to have a `lqa` from 1C0 and one from 1D0 among its data
START = [0x24FF80D1, 0x40800004, 0x24FFC0D0]
def placed_job(o, end):
    if o % 128 or o + 48 > end or W(o + 16) & 0xFE00007F != 0x42000006 or W(o + 20) >> 25 != 9 or W(o + 24) & 0xFE00007F != 0x42000005 or [W(o + 28 + 4 * k) for k in range(3)] != START: return None
    empty, stop = (W(o + a) >> 7 & 0x3FFFF for a in (16, 24)); used = len(d[o:end].rstrip(b'\0')); places = [p for p in range(0, 0x40000, 128) if used <= stop - p <= end - o]
    if len(places) != 1 or not stop <= empty <= 0x40000: return None
    return dict(kind='module', file=o, va=va(o), size=stop - places[0], entry=places[0], loads=[dict(at=places[0], file=0, bytes=stop - places[0], memory=empty - places[0], code=True)])
# The images of Sony's WWS job manager (its texts say WwsJob_): behind the signature stand eight halfwords, all in words of four bytes, and the code begins at +20. Two forms, both counted from what the numbers say about each other:
#   a job that runs anywhere: { end of the text, all memory, bytes of the image, the same again, empty memory, entry from the image's beginning, end of the text + 1, 8000 }. Small ones can have 0 in place of the end of the text, of that + 1 and of 8000
#   a whole program for one place: { place, all memory, bytes of the image, where its empty memory begins, size of that, entry in local store, some marks, 0 }. Seen with place 100 only
# The game names them by tables between its constants, or puts their addresses together in code: that no pointer in the data leads there says nothing
def wws(o, end):
    if o % 128 or o + 0x30 > end: return None
    text, memory, size, again, empty, entry, more, mark = (4 * x for x in struct.unpack_from('>8H', d, o + 16))
    if not 0x30 <= size <= end - o or size % 16: return None
    if size == again and memory == size + empty and size % 128 == 0 and 0x20 <= entry < (text or size) and text <= size and (more, mark) == ((text + 4, 0x20000) if text else (0, 0)): at = 0
    elif mark == 0 and text == 0x100 and text + size <= again and memory == again + empty - text and text + 0x20 <= entry < text + size and text + memory <= 0x40000: at = text
    else: return None
    return dict(kind='module', file=o, va=va(o), size=size, entry=entry, anywhere=not at, loads=[dict(at=at, file=0, bytes=size, memory=memory, code=True)])
modules = []; second = []
for k, o in enumerate(signed):
    if modules and o < modules[-1]['file'] + modules[-1]['size']: second.append((o, modules[-1])); continue      # nothing points to it: a part of the module
    if m := module(o, until(o, signed[k + 1:k + 2])) or placed_job(o, until(o, signed[k + 1:k + 2])) or wws(o, until(o, signed[k + 1:k + 2])): modules.append(m); continue
    e = until(o, signed[k + 1:k + 2]); reads = {(W(a) >> 7 & 0xFFFF) * 4 for a in range(o + 16, e - 3, 4) if W(a) >> 23 == 0x61}      # lqa: what it loads from fixed places
    if o % 128 == 0 and ({0x1C0, 0x1D0} <= reads or W(o + 16) >> 23 == 0x61 and [W(o + 20), W(o + 24), W(o + 28)] == [0x1C080082, 0x40800005, 0x24000082]): modules.append(dict(kind='policy', file=o, va=va(o), size=until(o, [x for x in signed[k + 1:] if va(x) in address or module(x, until(x, [])) or old_job(x, until(x, [])) or wws(x, until(x, []))]) - o)); continue
    if m := middle_job(o, e) or old_job(o, e): modules.append(m); continue
    odd(o, e - o, 'a raw image with a signature', signature=d[o:o + 16].hex(), then=[W(o + 16 + 4 * k) for k in range(4)], pointers=address.get(va(o), [])[:4], length=length(o, e))
progs += modules; progs.sort(key=lambda p: p['file'])
for n, a in listed:                                                             # only now are all programs known. Below, one of the two would be dropped, and a wrong line could take away a program that was found without it
    if b := next((b for b in progs if b is not a and a['file'] < b['file'] + b['size'] and b['file'] < a['file'] + a['size']), None): sys.exit(f"images, line {n}: {a['va']:X} overlaps another program ({b['kind']}), at {b['va'] or b['file']:X}")
for a, b in list(zip(progs, progs[1:])):
    if a['file'] + a['size'] > b['file']: odd(b['file'], b['size'], f"a program ({b['kind']}) that begins inside another one, at {a['file']:X}"); progs.remove(b)
unknown.sort(key=lambda u: u['file'])
# ---- returns that belong to nobody
left = [o for o in data if W(o) == 0x35000000 and not inside(o) and not any(u['file'] <= o < u['file'] + u['size'] for u in unknown)]; groups = []
for o in left:
    if groups and o - groups[-1][-1] < 0x2000 and not any(groups[-1][-1] < p['file'] < o for p in progs): groups[-1].append(o)
    else: groups.append([o])
out.mkdir(parents=True, exist_ok=True)
for k, p in enumerate(progs):
    p['image'] = f"{k:02}_{p['kind']}_{p['file']:X}.{'elf' if p['kind'] == 'elf' else 'bin'}"; (out / p['image']).write_bytes(d[p['file']:p['file'] + p['size']])
json.dump(dict(programs=progs, returns_outside=[dict(first=g[0], last=g[-1], count=len(g)) for g in groups], **(dict(unknown=unknown) if unknown else {})), open(out / 'index.json', 'w'), indent=1)
count = lambda kind: sum(p['kind'] == kind for p in progs)
print(f"{len(progs)} programs: {count('elf')} ELFs, {count('job')} jobs, {count('policy')} policy module{'' if count('policy') == 1 else 's'}, {f"{count('module')} modules, " if count('module') else ''}{sum(p['size'] for p in progs if p['kind'] == 'job'):,} bytes of jobs")
print('returns outside:', [(hex(g[0]), hex(g[-1]), len(g)) for g in groups])
for p in progs:
    if p['kind'] == 'job': print(p['image'], hex(p['size']), [hex(x) for x in p['header'][:4]], [hex(x) for x in p['info'][:6]])
for o, p in second: print(f"{p['image']}: at +{o - p['file']:X} stands a second signature; no pointer leads there, so it was taken as a part of this module")
if unknown:
    print(f'UNKNOWN: {len(unknown)} things that look like SPU programs and are NOT translated:'); place = lambda x: '-' if x is None else f'{x:08X}'
    for u in unknown: print(f"  file {u['file']:08X}, address {place(u['va'])}, up to {u['size']:X} bytes: {u['what']}" + (f", then {' '.join(f'{x:08X}' for x in u['then'])}, " + ('pointers at ' + ' '.join(place(va(x)) for x in u['pointers']) if u['pointers'] else 'no pointer in the data') + (f", with the length {u['length']:X} behind it" if u['length'] else '') if 'then' in u else ''))
