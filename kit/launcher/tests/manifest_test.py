"""Which settings get into recomplauncher.json: python tests/manifest_test.py      in the folder of a game (its game.txt is read, nothing in it is changed)
A list with one choice and the sound devices of the PC that packs have to stay out: RecompLauncher refuses the first (seen on 28 December 2026, no package of that PC passed), and the second are names of somebody's devices."""
import json, subprocess, sys, tempfile
from pathlib import Path
K = Path(__file__).resolve().parents[2]
def row(key, part, *values): return dict(key=key, page='Page', label=key, help='', part=part, name=key, otherwise=values[0], is_key=part == 'keys', values=[dict(label=v, value=v) for v in values])
rows = [row('two', 'game', 'a', 'b'), row('one', 'game', 'a'), row('sound_device', 'sound', 'auto', 'Headphones of somebody'), row('key_up', 'keys', 'W')]
with tempfile.TemporaryDirectory() as d:
    d = Path(d); (d / 'options.json').write_text(json.dumps(rows), 'utf-8'); r = subprocess.run([sys.executable, '-B', str(K / 'launcher/packaging/make_manifest.py'), str(d / 'options.json'), str(d / 'out.json')], capture_output=True, text=True)
    if r.returncode: sys.exit('make_manifest.py failed: ' + r.stderr[-400:])
    text = (d / 'out.json').read_text('utf-8'); m = json.loads(text); got = [s['id'] for s in m['settings']]
# what their guide asks for beyond the schema, with the kit's own checker; and the rows that were wrong until 28 December 2026: code 5, and saves that lay outside of what the launcher keeps
sys.path.insert(0, str(K / 'tools')); import check_easy_setup, game_file, where; also = [x for x in check_easy_setup.check(m, None, {}) if x]; g = game_file.of(where.need_game()).game
if m.get('repo', '') != (g.repo or '') or (g.storage and m['system']['minimum']['storage'] != g.storage) or '--game={input:game}' not in m['prepare']['args'] or m['prepare'].get('keeps_copy') or any(len(v.split(', ')) > s['bindings']['max'] for s in m['settings'] if 'bindings' in s for v in s['defaults'].values()) or 'Windows' in m['actions'][0]['help']: also.append('repo, storage, arguments the number of keys or the words about the saves')
got += also; ok = got == ['two', 'keys'] and 'somebody' not in text; print('all right' if ok else 'WRONG: ' + str(got)); sys.exit(not ok)
