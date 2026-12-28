"""Places of SPU programs that the translator cannot see, named with `entry` in the list of game.txt ([spu] natives): python ../kit/tests/spu/entries_test.py        in the folder of a game that has such a line; no compiler.
Each named place can be entered afterwards. A program with other contents, one that is not there and an address without code end the translation: before, such a line did nothing, and only the speed showed it."""
import json, os, re, shutil, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools')); import game_file, where; K = where.enter(); T = (K / 'tools/spu/translate.py').resolve(); G = game_file.of(); bad = 0
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
lines = [l for l in Path(G.spu.natives).read_text('utf8').splitlines() if re.search(r'\sentry\s*$', l)] if G.spu.natives else []
if not lines: sys.exit('the game names no entry')
image, sha, at, _ = lines[0].split(); at = int(at, 16); src = Path(G.programs[0].spu)
with tempfile.TemporaryDirectory() as t:
    t = Path(t); d = t / 'spu'; d.mkdir(); json.dump(dict(programs=[p for p in json.load(open(src / 'index.json'))['programs'] if p['image'] == image]), open(d / 'index.json', 'w')); shutil.copy2(src / image, d)
    def run(text):
        o = t / 'o'; shutil.rmtree(o, ignore_errors=True); (t / 'list.txt').write_text(text); r = subprocess.run([sys.executable, '-I', '-B', '-X', 'utf8', str(T), '--natives', str(t / 'list.txt'), str(d), str(o)], capture_output=True, text=True, env={k: v for k, v in os.environ.items() if k[:4] != 'TMX_'})
        return r.returncode, (r.stdout + r.stderr).strip(), ''.join(f.read_text('utf8') for f in o.glob('p*.cpp')) if o.exists() else ''
    case = f'case 0x{at:X}:'; rc, said, code = run('; none\n'); say(rc == 0 and case not in code, f'without the list nobody can enter {image} at {at:X}'); rc, said, code = run(lines[0] + '\n'); say(rc == 0 and case in code, 'with it one can')
    for what, line, words in (('other contents', lines[0].replace(sha, '0' * 40), 'are other ones'), ('a program that is not there', lines[0].replace(image, '99_job_X.bin'), 'not there'), ('an address without code', f'{image} {sha} 3FFF0 entry', 'no code at 3FFF0')):
        rc, said, _ = run(line + '\n'); say(rc != 0 and words in said, f'refused: {what}: {said.splitlines()[-1][-150:] if said else ""}')
print('all right' if not bad else f'{bad} bad'); sys.exit(bad != 0)
