"""Two hidden copies at once, that can only reach each other (127.0.0.1): python tools/duo.py NAME SECONDS PLAN_A [PLAN_B [PLAN_C]]
PLAN: a file of lines "WHAT THE LOG SAYS (regular expression) | SECONDS LATER | PRESSES (as TMX_PRESS, seconds from then)", one after the other; PRESSES with * in front come again every 4 seconds until the next line begins. Goes through the shared queue by itself. Logs and pictures: build/runs/NAME/a and b.
Without PLAN_B only one copy runs; the third starts when the second has ended (DUO_B_SECONDS). Each copy has its own user folder, made from build/online/user_start (the installed files, 2.7 GB, are links to the same ones)."""
import os, re, shutil, subprocess, sys, time
from pathlib import Path
if os.environ.get('DUO_IN_QUEUE') != '1': sys.exit(subprocess.call([sys.executable, Path('kit.txt').read_text().strip() + '/tools/run_queue.py', '--minutes', '5', sys.executable, *sys.argv], env=dict(os.environ, DUO_IN_QUEUE='1')))
name, seconds, plans = sys.argv[1], int(sys.argv[2]), sys.argv[3:]; copies = []
START = 'TMX_EXACT_REPORTS TMX_DIRECT TMX_RELAY TMX_RELAY_SHOW TMX_ANSWERS TMX_ABOVE'.split()
for k, plan in enumerate(plans):
    o = Path('build/runs') / name / 'abc'[k]; shutil.rmtree(o, ignore_errors=True); o.mkdir(parents=True); shutil.copytree('build/online/user_start', o / 'user', copy_function=lambda a, b: os.link(a, b) if os.path.getsize(a) > 1 << 20 else shutil.copy2(a, b)); (o / 'press.txt').write_text(''); (o / 'log.txt').write_text('')
    env = dict(os.environ, **{v: os.environ.get(v, '1') for v in START}, TMX_RING='ram', TMX_HIDDEN_WINDOW='1', TMX_NO_BOX='1', TMX_SECONDS=os.environ.get('DUO_' + 'ABC'[k] + '_SECONDS', str(seconds)), TMX_LOG=f'{o.as_posix()}/log.txt', TMX_USER=f'{o.as_posix()}/user', TMX_PRESS=f'@{o.as_posix()}/press.txt', TMX_PRESS_MS='100', TMX_SHOT=f'{o.as_posix()}/shots', TMX_ONLINE=os.environ.get('DUO_ONLINE', '1'), TMX_ONLINE_HERE='1', TMX_ONLINE_NAME=['HostOne', 'GuestTwo', 'GuestTwo'][k], TMX_TRACE_ONLINE=os.environ.get('TMX_TRACE_ONLINE', '1'))
    if 'pad:' in Path(plan).read_text(): env['TMX_PLUG'] = f'@{o.as_posix()}/plug.txt'      # two pretended controllers in this copy: PRESSES that begin with pad: go to them (p2=start: the second one)
    env.setdefault('TMX_SHOT_AT', '+2s'); steps = [[x.strip() for x in l.split('|')] for l in Path(plan).read_text().splitlines() if l.strip() and l[0] != ';']
    copies.append(dict(o=o, steps=steps, at=0, due=0, seen=0, go=lambda env=env, o=o: subprocess.Popen([str(Path('build/runtime/tmx.exe').resolve())], env=env, stdout=open(o / 'out.txt', 'w'), stderr=subprocess.STDOUT)))
for c in copies[:2]: c['p'] = c['go']()
while any('p' not in c or c['p'].poll() is None for c in copies):
    time.sleep(0.2)
    if len(copies) == 3 and 'p' not in copies[2] and copies[1]['p'].poll() is not None: copies[2]['p'] = copies[2]['go']()
    for c in copies:
        if 'p' not in c: continue
        if c['at'] >= len(c['steps']): continue
        what, later, press = c['steps'][c['at']]; now = time.time()
        if c.get('again') and now >= c['again'][0]:
            with open(c['o'] / 'press.txt', 'a') as f: f.write(c['again'][1] + '\n')
            c['again'] = (now + 4, c['again'][1])
        if not c['due']:
            s = (c['o'] / 'log.txt').read_text('utf8', errors='replace'); m = re.compile(what).search(s, c['seen'])
            if m: c['due'] = now + float(later); c['seen'] = m.end(); c['again'] = None; print(f"{c['o'].name}: {what}", flush=True)
        if c['due'] and now >= c['due']:
            if press:
                with open(c['o'] / ('plug.txt' if press.startswith('pad:') else 'press.txt'), 'a') as f: f.write(press.lstrip('*').removeprefix('pad:') + '\n')
                if press[0] == '*': c['again'] = (now + 4, press[1:])
            c['at'] += 1; c['due'] = 0
for c in copies: print(c['o'].name, 'exit', c['p'].returncode, 'steps', c['at'], 'of', len(c['steps']))
