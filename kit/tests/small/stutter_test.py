"""How evenly the pictures come (runtime/src/stutter.h), without a game: python tests/small/stutter_test.py [--mutate]
A film of 30 pictures a second may not fill the log, a single late picture has to stand out at every rate. --mutate plants mistakes; every one has to be noticed."""
import subprocess, sys, tempfile
from pathlib import Path
K = Path(__file__).resolve().parents[2]; sys.path.insert(0, str(K / 'tools')); import where
MAIN = r'''#include "stutter.h"
using namespace tmx::rt;
static int bad; static void is(bool x, const char* what) { if (!x) printf("wrong: %s\\n", what), bad++; }
int main() {
    { Pace p; int out = 0; is(p.sticks_out(40000), "the first pictures have nothing to be compared with"); for (int i = 0; i < 600; i++) { if (i >= 20) out += p.sticks_out(33400); p.add(33300 + i % 3 * 100); } is(!out, "a film of 30 a second is even"); is(p.sticks_out(60000), "a late one in it"); }
    { Pace p; for (int i = 0; i < 20; i++) p.add(8300); is(p.sticks_out(34000), "34 ms at 120"); is(!p.sticks_out(12000), "12 ms at 120"); is(p.sticks_out(12600), "half as long again"); p.add(900000); is(p.sticks_out(34000), "one long one before does not hide the next"); }
    { Pace p; for (int i = 0; i < 4; i++) p.add(33000); is(p.sticks_out(33000), "four are too few"); p.add(33000); is(!p.sticks_out(33000), "five are enough"); }
    { Pace p; for (int i = 0; i < 29; i++) p.add(16700); is(p.text().empty(), "29 pictures say nothing"); for (int i = 0; i < 297; i++) p.add(16700); p.add(50000); p.add(40000); p.add(60000); p.add(3000000); const std::string s = p.text(); is(s == "pace: 300 pictures in 5 s, 59 a second; the middle one took 16.7 ms, the slowest 1 % 50.0, the longest 60.0", s.c_str()); is(p.text().empty(), "it begins anew"); }
    printf("%s\\n", bad ? "" : "all right"); return bad;
}
'''
def wrong(t, text):
    (t / 'stutter.h').write_text(text, 'utf8'); (t / 'main.cpp').write_text(MAIN.replace('\\\\n', '\\n'), 'utf8')
    r = subprocess.run([str(where.CLANG_CL), '-nologo', '-std:c++20', '-EHsc', '-w', f'-I{t}', str(t / 'main.cpp'), f'-Fe{t / "a.exe"}', f'-Fo{t / "a.obj"}'], capture_output=True, text=True, errors='replace')
    if r.returncode: sys.exit((r.stdout + r.stderr)[:2000])
    r = subprocess.run([str(t / 'a.exe')], capture_output=True, text=True, timeout=20); return r.returncode, r.stdout.strip()
MISTAKES = [('took * 2 > s[have / 2] * 3', 'took > s[have / 2] * 3'), ('took * 2 > s[have / 2] * 3', 'took > s[have / 2]'), ('s[have / 2] * 3', 's[have - 1] * 3'), ('have < 5', 'have < 4'), ('have < 5', 'have < 6'), ('if (took < PAUSE) all', 'all'), ('all.size() < 30', 'all.size() < 29'), ('c / 100', 'c / 50'), ('/ 1000.); all.clear(); return b;', '/ 1000.); return b;')]
if __name__ == '__main__':
    good = (K / 'runtime/src/stutter.h').read_text('utf8')
    with tempfile.TemporaryDirectory(prefix='tmx_stutter_') as t:
        bad, said = wrong(Path(t), good); print(said); failed = bool(bad)
        if '--mutate' in sys.argv and not bad:
            n = 0
            for a, b in MISTAKES:
                assert good.count(a) == 1, a
                seen = wrong(Path(t), good.replace(a, b))[0] != 0; n += seen; print('noticed    ' if seen else 'NOT NOTICED', a, '->', b)
            print(f'{n} of {len(MISTAKES)} mistakes noticed'); failed = n != len(MISTAKES)
    sys.exit(failed)
