"""The panel "Recomp Settings" in a short hidden run, by keyboard: python tools/menu_test.py NAME menu|pause [SECONDS]      needs build/saves/first. Pictures and log in build/runs/NAME; ends with the number of mistakes
menu: Options of the main menu, every row changed and changed back, the defaults, the way out. pause: the first race, resolution and frame rate from the pause menu, and the race goes on with them"""
import os, re, subprocess, sys, time
from pathlib import Path
sys.path[:0] = ['tools', 'analysis']; N, MODE = sys.argv[1:3]; D = Path('build/runs') / N; LONG = int(sys.argv[3]) if len(sys.argv) > 3 else 170 if MODE == 'pause' else 150
assert MODE in ('menu', 'pause') and not D.exists(), 'mode, or the run is there already'; bash = 'C:/Program Files/Git/bin/bash.exe'; Path('build/live').mkdir(exist_ok=True)
env = {**os.environ, 'FIRST': '9999:start', 'SAVE': os.environ.get('SAVE', 'build/saves/first'), 'SHOTS': '+600s', 'TMX_KEYS': f'{D.as_posix()}/keys.txt', 'TMX_PLUG': '9999:cross/1', 'TMX_STATE': '1', 'TMX_STATS': '1', 'TMX_TRACE_MENU': '1'}
game = subprocess.Popen([bash, 'tools/live.sh', 'start', N, str(LONG)], env=env, stdout=open(f'build/live/{N}.txt', 'w'), stderr=subprocess.STDOUT); bad = []; BORN = time.time()
def log(): return (D / 'log.txt').read_text('utf8', 'replace') if (D / 'log.txt').exists() else ''
def say(*a): print(f'{time.time() - T0:6.1f}', *a, flush=True)
def check(ok, what): say('ok   ' if ok else 'WRONG', what); ok or bad.append(what)
def end():                                                           # the run that this script began has done its work: it ends now, so that the queue is free for others
    ps = "Get-Process reflex -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq '%s' -and $_.StartTime -gt [DateTimeOffset]::FromUnixTimeSeconds(%d).LocalDateTime } | Stop-Process" % (Path('build/runtime/reflex.exe').resolve(), BORN); subprocess.run(['powershell', '-NoProfile', '-Command', ps]); game.wait(30); say(f'{len(bad)} wrong'); sys.exit(bool(bad))
def press(key, wait=0.45, hold=0.1):
    with open(D / 'keys.txt', 'ab') as f: f.write(f'{key}/{hold}\n'.encode())
    time.sleep(hold + wait)
def picture(name): subprocess.run([bash, 'tools/live.sh', 'do', N, '', '0'], stdout=subprocess.DEVNULL); p = D / 'now.png'; p.exists() and p.replace(D / f'p_{name}.png')
def ini(part, key):
    p = D / 'user/settings.ini'; m = re.search(rf'^\[{part}\]\n((?:(?!\[).*\n)*)', p.read_text('utf8') + '\n', re.M) if p.exists() else None; m = m and re.search(rf'^{key} *= *([^;\n]*?) *(?:;.*)?$', m[1], re.M); return m and m[1]
def pace(want, what):                                                 # the last whole five seconds, as the drawing thread told them; a full processor can hold it back, then the number stands here all the same
    n = len(log()); t = time.time()
    while len(x := re.findall(r'a flip takes ([\d.]+) ms', log()[n:])) < 2 and time.time() - t < 14: press('W', 0.1, 0.8)
    check(x and abs(float(x[-1]) - 1000 / want) < 50 / want, f'{what}: a picture takes {x} ms, {want} a second wanted')
T0 = time.time()
while 'riders' not in log() and 'MXUI' not in log():
    time.sleep(0.5)
    if game.poll() is not None: sys.exit('did not start')
T0 = time.time(); time.sleep(10); (D / 'keys.txt').write_bytes(b'')
ROWS = dict(re.findall(r'^    \{ "(\w+)", "\w+", "[^"]*", "(?:[^"\\]|\\.)*", ("\w+", "\w+")', Path('launcher/src/options.cpp').read_text('utf8'), re.M)); ROWS = {k: re.findall(r'"(\w+)"', v) for k, v in ROWS.items()}
KROWS = re.findall(r'"(\w+)"', re.search(r'kRows\[\] = \{(.*?)\}', Path('src/gamemenu.cpp').read_text('utf8'))[1]); FIRST = {k: v for k, v in re.findall(r'^    \{ "(\w+)", "\w+", "[^"]*", "(?:[^"\\]|\\.)*", "\w+", "\w+", "([^"]*)"', Path('launcher/src/options.cpp').read_text('utf8'), re.M) if k in KROWS and k not in ('resolution', 'frame_rate')}   # what the table says; the other two are chosen to suit the PC
KROWS = [k for k in KROWS if k not in re.findall(r'menu: no row (\w+)', log())]
def lead(rules, until, seconds): return subprocess.run([sys.executable, 'tools/auto.py', N, rules, until, str(seconds)]).returncode == 0
START = 'Popup=cross/2; Intro Video=start; Studio=start; Publisher=start; Legal=start; Title=start; Load Game=cross/3; '
def change(i, key):                                                  # the row in front: one to the side, the file has it, and back
    old = ini(*ROWS[key]); n = len(log()); press('Right', 0.4); new = ini(*ROWS[key]); back = 'Left'
    if new == old: press('Left', 0.4); new = ini(*ROWS[key]); back = 'Right'
    only = key == 'sound_device' and new == old; check(new != old or only, f'{key}: {old} -> {new}' + (' (one output only)' if only else '')); picture(f'row_{i}_{key}')
    if not only: check(f'menu: {key} = {new}' in log()[n:], 'the log says so'); press(back, 0.4); check(ini(*ROWS[key]) == old, f'{key}: back to {ini(*ROWS[key])}')
if MODE == 'menu':
    check(lead(START, 'Main Menu Page', 60), 'the main menu'); check('has our part' in log(), 'the page and the script have our part'); time.sleep(1.5); press('F', 0.5); check(lead('x=none', 'Options Page', 5), 'the Options'); time.sleep(1); picture('options')
    for i in range(13): press('Down', 0.18)
    time.sleep(0.5); picture('entry'); press('Enter', 0.8); picture('panel')
    for i, k in enumerate(KROWS): change(i, k); press('Down', 0.3)
    first = {k: ini(*ROWS[k]) for k in KROWS}; [press('Up', 0.15) for _ in KROWS]; press('Right' if first['resolution'] == '1280x720' else 'Left', 0.4); check(ini(*ROWS['resolution']) != first['resolution'], 'resolution changed once more'); [press('Down', 0.15) for _ in KROWS]
    n = log().count('menu: the defaults'); press('Enter', 1.2); check(log().count('menu: the defaults') == n + 1 and all(ini(*ROWS[k]) == v for k, v in FIRST.items()), f'Reset to defaults: {({k: ini(*ROWS[k]) for k in KROWS})}'); picture('defaults')
    press('Esc', 1); picture('left'); press('Esc', 1.5); picture('main')
else:
    asks = lambda: log().count('menu: the panel asks')
    check(lead(START + 'Loading=start/3; Race and Ride Events=cross/2; Race and Ride Page=cross/2; Main Menu Page=cross/3; Event Intro=start/2; Career Welcome=cross/2; FrontEnd=none; Page=cross/4', 'Waypoint Single', 110), 'the race'); time.sleep(4); press('W', 0.2, 2.5); press('Esc', 1.5); picture('pause')
    for i in range(8):                                               # down the list until the panel is there
        n = asks(); time.sleep(0.7)
        if asks() > n: break
        press('Down', 0.3)
    check(asks() > n, f'the entry is number {i + 1} of the pause menu'); picture('entry'); press('Enter', 0.7)
    old = ini(*ROWS['resolution']); press('Right', 0.6); check(ini(*ROWS['resolution']) == '1920x1080', f'resolution {old} -> {ini(*ROWS["resolution"])}'); press('Down', 0.3); old = ini(*ROWS['frame_rate']); press('Right' if old == '30' else 'Left', 0.6); new = ini(*ROWS['frame_rate']); check(new != old, f'frame rate {old} -> {new}'); picture('changed')
    press('Esc', 0.8); n = asks(); time.sleep(0.8); check(asks() > n, 'Back leads to the list, the panel stays beside its entry'); picture('left'); press('Esc', 0.3); press('Space', 1.2); picture('after'); press('W', 0.1, 4); picture('riding'); pace(int(new), 'the race goes on')
end()
