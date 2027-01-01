"""Packs a disc image as a CHD of version 5, for tests: pack(image, ways) -> bytes. Every way of packing that "chdman createdvd" may use can be asked for; each block takes, of those that make it smaller, the one that was used least; used says how often. Written from libchdr's reader (third_party/libchdr). It packs badly, and that is no matter here: for a real one use chdman"""
import lzma, re, struct, zlib
def table(poly, size): r = [0] * 256; top = 1 << size - 1; full = (1 << size) - 1; [r.__setitem__(i, _shift(i << size - 8, poly, top, full)) for i in range(256)]; return r
def _shift(x, poly, top, full):
    for _ in range(8): x = (x << 1 ^ (poly if x & top else 0)) & full
    return x
CCITT, FLAC16, FLAC8 = table(0x1021, 16), table(0x8005, 16), table(7, 8)
def crc16(b, t, r):
    for x in b: r = (r << 8 & 0xffff) ^ t[r >> 8 ^ x]
    return r
def crc8(b):
    r = 0
    for x in b: r = FLAC8[r ^ x]
    return r
used = {}
def bits(v):                                                           # [(number, how many bits)]
    s = ''.join(format(int(x), f'0{k}b') for x, k in v if k); s += '0' * (-len(s) % 8); return int(s, 2).to_bytes(len(s) // 8, 'big') if s else b''
def by_zlib(b): c = zlib.compressobj(9, zlib.DEFLATED, -15); return c.compress(b) + c.flush()
def by_lzma(b): return lzma.compress(b, lzma.FORMAT_ALONE, filters=[dict(id=lzma.FILTER_LZMA1, dict_size=1 << 16, lc=3, lp=0, pb=2)])[13:]
def by_zstd(b):                                                        # runs of one byte as such, the rest as it is
    R = [(m.start(), m.end()) for m in re.finditer(rb'(.)\1{15,}', b, re.S)]; P, at = [], 0
    for x, y in R + [(len(b), len(b))]: P += [(0, b[at:x])] * (x > at) + [(1, b[x:y])] * (y > x); at = y
    return b'\x28\xb5\x2f\xfd\xa0' + struct.pack('<I', len(b)) + b''.join((len(d) << 3 | kind << 1 | (i == len(P) - 1)).to_bytes(3, 'little') + (d[:1] if kind else d) for i, (kind, d) in enumerate(P))
def by_huff(b):                                                        # only where there are 16 different bytes at most: each gets 4 bits
    S = set(b)
    if len(S) > 16: return None
    S = sorted(S | set([x for x in range(256) if x not in S][:16 - len(S)])); return bits([(0, 3), (0, 3), (1, 3), (0, 3), (0, 3), (0, 3), (1, 3), (7, 3)] + [(x in S, 1) for x in range(256)] + [(S.index(x), 4) for x in b])
def by_flac(b):                                                        # the image as sound of 16 bits in stereo, samples as they are; a side that is the same all the time once
    n = len(b) // 4
    while n > 2048: n //= 2
    out = b'L'
    for i in range(len(b) // 4 // n):
        p = b[i * n * 4:(i + 1) * n * 4]; h = b'\xff\xf8\x79\x18' + bytes([i]) + struct.pack('>H', n - 1); h += bytes([crc8(h)]); f = h + b''.join(b'\0' + v[:2] if v == v[:2] * n else b'\2' + v for v in (b''.join(p[k + 1:k + 2] + p[k:k + 1] for k in range(c, len(p), 4)) for c in (0, 2))); out += f + struct.pack('>H', crc16(f, FLAC16, 0))
    return out
WAYS = dict(lzma=by_lzma, zlib=by_zlib, huff=by_huff, flac=by_flac, zstd=by_zstd)
def pack(image, ways=('lzma', 'zlib', 'huff', 'flac'), hunk=4096, unit=2048, version=5, parent=b'', plain=False):      # plain: nothing is packed (createdvd -c none)
    image += bytes(-len(image) % 2048); H = [image[i:i + hunk].ljust(hunk, b'\0') for i in range(0, len(image), hunk)]; head = lambda names, at: b'MComprHD' + struct.pack('>II', 124, version) + b''.join(n.encode() for n in names).ljust(16, b'\0') + struct.pack('>QQQII', len(image), at, 0, hunk, unit) + bytes(40) + parent.ljust(20, b'\0')
    if plain: first = -(-(124 + 4 * len(H)) // hunk); return (head((), 124) + b''.join(struct.pack('>I', first + i) for i in range(len(H)))).ljust(first * hunk, b'\0') + b''.join(H)
    out, at, kinds, more, raw, seen, count = [], 124, [], [], b'', {}, [0] * 5
    for i, b in enumerate(H):
        sum_ = crc16(b, CCITT, 0xffff); p = None
        if b in seen: kinds.append(5); more.append((seen[b], 24)); raw += b'\5' + bytes(3) + seen[b].to_bytes(6, 'big') + bytes(2); continue      # the same as an earlier one
        seen[b] = i; k, p = 4, b                                         # as it is
        for n in sorted(range(len(ways)), key=lambda n: count[n]):
            if (q := WAYS[ways[n]](b)) is not None and len(q) < hunk: k, p = n, q; break      # chdman takes only what is smaller, and the reader refuses anything else
        count[k] += 1
        kinds.append(k); more += [] if k == 4 else [(len(p), 24)]; more.append((sum_, 16)); raw += bytes([k]) + len(p).to_bytes(3, 'big') + at.to_bytes(6, 'big') + struct.pack('>H', sum_); out.append(p); at += len(p)
    used.clear(); used.update({w: count[n] for n, w in enumerate(ways)}, none=count[4]); m = bits([(4, 4)] * 16 + [(k, 4) for k in kinds] + more); return head(ways, at) + b''.join(out) + struct.pack('>I', len(m)) + (124).to_bytes(6, 'big') + struct.pack('>HBBBB', crc16(raw, CCITT, 0xffff), 24, 24, 0, 0) + m + bytes(16)
