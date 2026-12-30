"""tools/scan/users.py finds who uses an address, on a made-up program, and its own check notices nine planted mistakes: python kit/tests/scan/users_test.py        no game"""
import subprocess, sys, tempfile
from pathlib import Path
F = Path(__file__).resolve().parents[2] / 'tools/scan/users.py'; text = F.read_text('utf8'); bad = 0
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
def run(p): r = subprocess.run([sys.executable, '-I', str(p), '--self-test'], capture_output=True, text=True, encoding='utf-8'); return r.returncode, r.stdout + r.stderr
code, out = run(F); say(code == 0 and out.count('ok  ') == 5, 'its own check'); print(out if code else '', end='')
MISTAKES = [('pools are not followed', "x = s.word(c) if r == 2 or", "x = s.word(c) if r == 2 and"), ('mr is not followed', 'held.update({r: h} if h else {})', 'pass'), ('a call forgets nothing', '(0, *range(3, 13))', '()'), ('a call forgets everything', '(0, *range(3, 13))', 'range(3, 32)'),
    ('the end of a function forgets', '((ra != 1) | (rt < 14))', '(ra != 99)'), ('offsets have no sign', 'v -= (v & 0x8000) << 1', 'v -= 0'), ('reading the variable is not told', "yield a, begin, c, h[1] + f' [{c:X}]'", 'pass'),
    ('the address itself is not told', 'yield a, begin, x, held[t][1]', 'pass'), ('a text is not found', 're.escape(text.encode())', "b'~~~'")]
with tempfile.TemporaryDirectory() as t:
    for name, old, new in MISTAKES:
        p = Path(t) / 'users.py'; p.write_text(text.replace(old, new), encoding='utf8'); say(text.count(old) == 1 and run(p)[0] != 0, f'noticed: {name}')
sys.exit(bad != 0)
