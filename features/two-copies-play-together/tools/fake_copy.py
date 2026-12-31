"""Copies that lie, to test the online service of a real hidden one: python tools/duo.py NAME 100 tools/plans/invite_only.txt   and beside it   python tools/fake_copy.py SECONDS
Only 127.0.0.1. With "flood" as a second word (plan look.txt): Anna's game is full, Eve invites again and again after 60 s, Anna once after 65 s, and Anna's game is over after 85 s.
"Anna" is honest and gets invited; "Eve" says that she has Anna's number, floods with invitations and wants to come in without one. Written by an AI (Claude)."""
import os, re, socket, struct, sys, time
GAME, PORTS = b'Mercenaries 2 BLUS30056, 2', range(27856, 27860)
class Copy:
    def __init__(s, name, about):
        s.name, s.about, s.me = name, about, int.from_bytes(os.urandom(8), 'big') | 1; s.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.s.bind(('127.0.0.1', 0)); s.s.setblocking(False); s.visit = 7; s.host = s.at = None; s.back = 0; s.n = 1; s.out = []; s.got = []; s.seen = 0; s.last = 0; s.sent = 0
    def head(s, kind, to): return b'TMXC' + bytes([3, kind]) + struct.pack('>QQ', s.me, to) + (struct.pack('>Q', s.back) if kind != 1 else b'')
    def text(s, t): return struct.pack('>H', len(t)) + t
    def hello(s, to, at): s.s.sendto(s.head(1, to) + struct.pack('>IQQ', s.visit if to else 0, 99, s.back if to else 0) + s.text(GAME) + s.text(s.name.encode()) + s.text(s.about.encode() if to else b''), at)
    def say(s, t): s.out.append((s.n, t)); s.n += 1
    def step(s):
        t = time.time()
        while True:
            try: d, a = s.s.recvfrom(4096)
            except (BlockingIOError, ConnectionResetError): break
            if d[:4] != b'TMXC': continue
            who, to = struct.unpack('>QQ', d[6:22])
            if d[5] != 1: d = d[:22] + d[30:]      # our token given back
            if d[5] == 1 and to == s.me: s.host, s.at = who, a; s.back = struct.unpack('>Q', d[26:34])[0]; s.hello(who, a) if not s.sent else None; s.sent = 1
            elif d[5] == 2:
                v, n = struct.unpack('>II', d[22:30]); s.s.sendto(s.head(3, who) + d[22:30], a)
                if n > s.seen: s.seen = n; s.got.append(d[30:].decode()); print(f'{t - T:5.1f} {s.name} hears {d[30:].decode()!r}'[:230], flush=True)
            elif d[5] == 3 and s.out and struct.unpack('>I', d[26:30])[0] == s.out[0][0]: s.out.pop(0); s.last = 0
        if s.host and s.out and t - s.last > .2: s.last = t; s.s.sendto(s.head(2, s.host) + struct.pack('>II', s.visit, s.out[0][0]) + s.out[0][1].encode(), s.at)
        if int(t * 2) != getattr(s, 'beat', 0):
            s.beat = int(t * 2)
            if s.host: s.hello(s.host, s.at)
            else: [s.hello(0, ('127.0.0.1', p)) for p in PORTS]
def value(t, k): m = re.search(rf'^{k}=(.*)$', t, re.M); return m[1] if m else ''
T = time.time(); end = T + float(sys.argv[1]); anna = Copy('Anna', 'NOW=0\nUID=77\n'); eve = Copy('Eve', 'NOW=0\nUID=88\n'); flood = tried = 0; joined = False
if sys.argv[2:] == ['flood']:
    B = 'PORT=1000\nUGID=x\nMP=2\nB-version=mercs2-ps3_ver_1315378919\nB-U-AcceptType=1\nB-U-Mission=VzaCon001\nB-U-Character=1\nB-U-Map=vz\nB-U-FriendlyFire=0\n'; anna.about = 'NOW=700\nUID=77\nGID=700\nAP=2\nGUEST=Carl\nGUESTID=99\n' + B; eve.about = 'NOW=555\nUID=88\n'; said = 0; n = 0
    while not anna.host and time.time() < end + 200: anna.step(); time.sleep(.01)      # the clock begins when the game is there: it may have waited in the queue
    T = time.time(); end = T + float(sys.argv[1])
    while time.time() < end:
        t = time.time() - T; anna.step(); eve.step(); time.sleep(.005)
        if t > 60 and eve.host and not eve.out: n += 1; eve.say('DO=INVITE\nNEW=1\nKEY=1\nGID=555\nUID=88\nPORT=1\nMP=2\n'); eve.say('DO=UNINVITE\n') if n % 2 else None
        if t > 65 and not said: said = 1; anna.say('DO=INVITE\nNEW=1\nKEY=1\nGID=700\nUID=77\n' + B)
        if t > 85: anna.about = 'NOW=0\nUID=77\n'
    sys.exit(print('Eve invited', n, 'times'))
def join(c, gid, uid, key=''): c.say(f'DO=JOIN\nGID={gid}\nUID={uid}\nPORT=1000\n' + (f'KEY={key}\n' if key else ''))
while time.time() < end:
    anna.step(); t = time.time()
    if anna.host: eve.step()
    if eve.host and t - T > 8: eve.about = 'NOW=0\nUID=77\n'      # now she says that she is Anna
    if eve.host and not eve.out and flood < 600: flood += 2; eve.say(f'DO=INVITE\nNEW=1\nKEY=1\nGID=555\nUID=88\nPORT=1\nMP=2\n'); eve.say('DO=UNINVITE\n')
    inv = next((g for g in anna.got if value(g, 'DO') == 'INVITE'), None)
    if inv and not tried: tried = t; gid, key = value(inv, 'GID'), value(inv, 'KEY'); print('Eve wants in: Anna\'s number, no key; Anna too, with a wrong key', flush=True); eve.out.clear(); flood = 999; join(eve, gid, 77); join(anna, gid, 77, 'WRONG')
    if tried and t - tried > 5 and tried > 1 and not joined: joined = True; print('Eve again with her own number; Anna with the key', flush=True); join(eve, gid, 88); join(anna, gid, 77, key)
    time.sleep(.01)
print('invitations that Eve sent:', flood if flood < 999 else 'many', '| Eve was told of the invitation:', any('INVITE' in g for g in eve.got))
print('Eve:', [value(g, 'REASON') or 'IN' for g in eve.got if value(g, 'DO') == 'ANSWER'], '| Anna:', [value(g, 'REASON') or 'IN' for g in anna.got if value(g, 'DO') == 'ANSWER'])
