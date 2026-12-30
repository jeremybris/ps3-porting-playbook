"""The display's signal for a game that asks for its pictures by it (rate_by_signal), without a game: python tests/small/signal_test.py [--mutate]
One signal has to stand for one picture at every rate, but the console's own signal stays where the game counts signals itself. --mutate plants mistakes in rate.h; every one has to be noticed."""
import subprocess, sys, tempfile
from pathlib import Path
K = Path(__file__).resolve().parents[2]; sys.path.insert(0, str(K / 'tools')); import where
MAIN = '#include "rate.h"\n#include <cstdio>\n#include <initializer_list>\nint main() { using namespace tmx::rt; for (unsigned own : { 30u, 60u }) for (unsigned r = 0; r <= 240; r++) printf("%u %u %u\\n", own, r, signal_period(r, own)); for (unsigned h : { 50u, 59u, 60u, 119u, 144u }) printf("%u ", signal_display(h)); }\n'
def wrong(t, text):
    (t / 'rate.h').write_text(text, 'utf8'); (t / 'main.cpp').write_text(MAIN, 'utf8')
    r = subprocess.run([str(where.CLANG_CL), '-nologo', '-std:c++20', '-EHsc', '-arch:AVX2', '-w', f'-I{t}', f'-I{K / "runtime/include"}', str(t / 'main.cpp'), f'-Fe{t / "a.exe"}', f'-Fo{t / "a.obj"}'], capture_output=True, text=True, errors='replace')
    if r.returncode: sys.exit((r.stdout + r.stderr)[:2000])
    *rows, last = subprocess.run([str(t / 'a.exe')], capture_output=True, text=True, timeout=20).stdout.splitlines(); bad = []
    for own, rate, us in (map(int, x.split()) for x in rows):
        want = 16683 if rate in (0, own, 59, 60) else 1000000 // rate
        if us != want: bad.append(f'own {own}, {rate} a second: {us} microseconds, expected {want}')
    if len(rows) != 482: bad.append(f'{len(rows)} rows')
    if last.split() != ['50', '60', '60', '119', '144']: bad.append(f'displays: {last}')
    return bad
MISTAKES = [('!rate || rate == own || rate == 59 || rate == 60 ?', 'rate <= 60 ?'), ('!rate || ', ''), ('rate == own || ', ''), ('rate == 59 || ', ''), (' || rate == 60', ''), ('hertz == 59 ? 60 : hertz', 'hertz')]      # the first: as it was before
if __name__ == '__main__':
    good = (K / 'runtime/src/rate.h').read_text('utf8')
    with tempfile.TemporaryDirectory(prefix='tmx_signal_') as t:
        bad = wrong(Path(t), good); print('\n'.join(bad[:10]) if bad else 'all right: 482 periods, 5 displays'); failed = bool(bad)
        if '--mutate' in sys.argv and not bad:
            n = 0
            for a, b in MISTAKES:
                assert good.count(a) == 1, a
                if a == '!rate || ': b = 'rate == ~0u || '      # no division by 0 in the test itself
                m = good.replace(a, b)
                if a == '!rate || ': m = m.replace('1000000 / rate', '1000000 / (rate ? rate : 1)')
                seen = bool(wrong(Path(t), m)); n += seen; print('noticed    ' if seen else 'NOT NOTICED', a, '->', b)
            print(f'{n} of {len(MISTAKES)} mistakes noticed'); failed = n != len(MISTAKES)
    sys.exit(failed)
