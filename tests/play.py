#!/usr/bin/env python3
"""A game's clock and its saving, in the app itself: a move that's taken back gives the whole time again, and when the card can't be
written it's said, once on each screen.    python3 -I tests/play.py     (after tools/wsl-build.sh, in Linux)"""
import os, re, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TREE = os.path.join(os.environ.get('ENV_DIR', os.path.expanduser('~/.cache/banana-twelve')), 'tree')
ID = re.search(r'APP_ID=(\w+)', open(HERE + '/packaging/names.sh').read())[1]
n = bad = 0
def check(what, ok, more=''):
    global n, bad
    n += 1; bad += not ok
    print('ok     ' if ok else 'FAILED ', what, '' if ok else more)
MOVES = 'b2b3 b4b3 Ga2 Ga3'
def game(two, clock): return f'two={two}\nlevel=1\npeels=1\nmine=0\nclock={clock}\nrow=0 0 0\nused=0 0\nmoves={MOVES}\nworth=\n'
def run(steps, save='', blocked=(), free=False):
    """the app with that game kept, where the files in blocked can't be written (a folder is in the way): how it ended, its log, the game's file after.
    free: they can be again, once it has been said"""
    d = tempfile.mkdtemp(); own = f'{d}/{ID}'
    os.makedirs(own)
    for f in blocked: os.mkdir(f'{own}/{f}.new')
    if save: open(f'{own}/match.save', 'w').write(save)
    open(f'{own}/settings.conf', 'w').write('updates=off\nfast=on\n')
    open(f'{d}/steps', 'w').write(steps + 'quit\n')
    open(f'{d}/no-wifi', 'w').close()
    env = {**os.environ, 'SDL_VIDEODRIVER': 'offscreen', 'SDL_AUDIODRIVER': 'dummy', 'XDG_CONFIG_HOME': d, 'APP_TEST_ADDRESS': f'{d}/no-wifi', 'APP_TEST_SEED': '7',
           'APP_PANEL': '640x480', 'APP_SCRIPT': f'{d}/steps', 'APP_SHOTS': os.environ.get('SHOTS', d)}
    p = subprocess.Popen(['timeout', '50', 'bash', TREE + '/tools/wsl-run.sh', 'app'], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    log = lambda: open(f'{own}/log.txt', encoding='utf8').read() if os.path.exists(f'{own}/log.txt') else ''
    while free and p.poll() is None:
        if 'saving: failed' in log():
            for f in blocked: os.rmdir(f'{own}/{f}.new')
            break
        time.sleep(.05)
    rc = p.wait()
    kept = f'{own}/match.save'
    m = re.search(r'^moves=(.*)$', open(kept).read(), re.M) if os.path.exists(kept) else None
    return rc, log(), len(m[1].split()) if m else 0
ON = 'wait 400\ntap 320 50\n'	# the game that was kept goes on
BACK = 'press L\n'
jobs = {
    'two, back': (ON + 'wait 5000\n' + BACK + 'wait 5500\n', game(1, 8)),
    'two, back, late': (ON + 'wait 5000\n' + BACK + 'wait 10500\n', game(1, 8)),
    'one, back': (ON + 'wait 5000\n' + BACK + 'wait 5500\n', game(0, 8)),
    'menu': (ON + 'wait 5000\npress Start\nwait 300\npress B\nwait 5500\n', game(1, 8)),
    'late': (ON + 'wait 10500\n', game(1, 8)),
    'well': (ON + (BACK + 'wait 400\n') * 2, game(1, 0)),
    'game': (ON + 'wait 300\n' + BACK + 'wait 700\nshot unsaved\nwait 200\n' + (BACK + 'wait 400\n') * 2, game(1, 0), ['match.save']),
    'game, then well': (ON + 'wait 300\n' + BACK + 'wait 3000\n' + BACK + 'wait 1000\n', game(1, 0), ['match.save'], True),
    'first move, back, again': ('wait 300\npage home\nwait 200\ntap 474 100\nwait 250\ntap 320 430\nwait 400\n' + ('tap 184 298\nwait 150\ntap 184 182\nwait 900\n' + BACK + 'wait 400\n') * 2, '', ['match.save']),
    'lid': (ON + 'wait 300\nlid\n' + BACK + 'wait 700\nopen\nwait 300\n', game(1, 0), ['match.save']),
    'record': (ON + 'wait 300\npress Start\nwait 200\npress Down\npress A\nwait 1000\n', game(0, 0), ['records.conf']),
    'settings': (('wait 300\npage settings\nwait 300\npress Right\n' + 'press A\nwait 300\n' * 2) * 2, '', ['settings.conf']),
}
with ThreadPoolExecutor(len(jobs)) as pool: got = dict(zip(jobs, pool.map(lambda j: run(*j), jobs.values())))
said = {k: g[1].count('saving: failed') for k, g in got.items()}
check('every run ended well', all(g[0] == 0 for g in got.values()), {k: g[0] for k, g in got.items() if g[0]})
check('two: 5 of 8 seconds gone, a move taken back, 5 more: still on', got['two, back'][2] == 3, got['two, back'][2])
check('two: that time runs out as well', got['two, back, late'][2] == 0, got['two, back, late'][2])
check('the same against the computer', got['one, back'][2] == 2, got['one, back'][2])
check('the menu gives no new time', got['menu'][2] == 0, got['menu'][2])
check('no move taken back: the time runs out', got['late'][2] == 0, got['late'][2])
check('a card that can be written: nothing is said', got['well'][2] == 2 and not said['well'], said['well'])
check("a game that can't be kept: said once, and the file is as it was", said['game'] == 1 and got['game'][2] == 4, (said['game'], got['game'][2]))
check('the card can be written again: the game is kept', got['game, then well'][2] == 2, got['game, then well'][2])
check('the first move taken back and made again: still said once', said['first move, back, again'] == 1, said['first move, back, again'])
check('with the lid shut: said when it opens', said['lid'] == 1 and got['lid'][1].index('script: open') < got['lid'][1].index('saving: failed'), said['lid'])
check("a record that can't be kept: said", said['record'] == 1, said['record'])
check("settings that can't be kept: said once on each screen", said['settings'] == 2, said['settings'])
print(n, 'checks,', bad, 'failed')
sys.exit(bad > 0)
