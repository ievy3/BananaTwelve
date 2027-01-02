#!/usr/bin/env python3
"""Monkeys at the handheld: the whole app, built with the sanitizers, under random buttons, taps, drags, lids and sleeps.
   make OUT=~/.cache/banana-twelve/obj-san SANITIZE=-fsanitize=address,undefined   (in the copy tools/wsl-build.sh makes)
   python3 -I tests/monkeys.py [how many] [seconds] [first seed]      (WSL; they run at the same time)
It fails when one crashes, hangs, or has the sanitizers say something. What a seed does is always the same."""
import os, random, re, subprocess, sys, tempfile
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
many, seconds, first = (int(a) for a in (sys.argv[1:] + ['6', '40', '1'][len(sys.argv) - 1:]))
ID = re.search(r'^APP_ID=(\w+)', open(here + '/packaging/names.sh').read(), re.M)[1]
BUTTONS = ['A'] * 8 + ['B', 'X', 'X', 'Y', 'Y', 'L', 'R', 'Start'] + ['Up', 'Down', 'Left', 'Right'] * 4
def script(r):
    s, pages = ['wait 300'], ['home', 'home', 'puzzles', 'rules', 'settings', 'language', 'about', 'records']
    spot = lambda: (r.randrange(0, 366), r.randrange(0, 480)) if r.random() < .7 else (r.randrange(366, 640), r.randrange(0, 480))
    for _ in range(seconds * 12):
        k = r.random()
        if k < .5: s.append('press ' + r.choice(BUTTONS))
        elif k < .78: s.append('tap %d %d' % spot())
        elif k < .86: s.append('drag %d %d %d %d' % (spot() + spot()))
        elif k < .89: s += ['down %d %d' % spot(), 'press ' + r.choice(BUTTONS), 'wait %d' % r.choice([0, 100, 400]), 'up %d %d' % spot()]
        elif k < .97: s.append('wait %d' % r.choice([20, 100, 300, 900]))
        elif k < .985: s += ['lid', 'wait 100', 'open']
        elif k < .99: s.append('wake')
        else: s.append('page ' + r.choice(pages))
    return '\n'.join(s + ['quit']) + '\n'
languages = ['', 'en'] + sorted(f[:-4] for f in os.listdir(here + '/assets/lang') if f.endswith('.tsv'))
runs = []
for seed in range(first, first + many):
    r, d = random.Random(seed), tempfile.mkdtemp(prefix='monkey')
    os.mkdir(f'{d}/{ID}'); open(d + '/no-wifi', 'w').close(); open(f'{d}/script', 'w').write(script(r))
    open(f'{d}/{ID}/settings.conf', 'w').write(f'updates=off\nfast={r.choice(["on", "off"])}\nlevel={r.randrange(1, 6)}\nrule={r.randrange(3)}\nclock={r.randrange(3)}\ntext={r.choice(languages)}\n')
    env = dict(os.environ, OBJ='san', SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', XDG_CONFIG_HOME=d, APP_TEST_ADDRESS=d + '/no-wifi', APP_TEST_SEED=str(seed), APP_SCRIPT=d + '/script', APP_PANEL=r.choice(['640x480', '1024x768']),
        ASAN_OPTIONS='detect_leaks=0', UBSAN_OPTIONS='print_stacktrace=1')
    runs.append((seed, d, subprocess.Popen(['timeout', '-s', 'KILL', str(seconds + 60), 'bash', here + '/tools/wsl-run.sh', 'app'], env=env, stdout=open(d + '/out', 'w'), stderr=subprocess.STDOUT)))
bad = 0
for seed, d, p in runs:
    rc, out = p.wait(), open(d + '/out').read()
    log = open(f'{d}/{ID}/log.txt').read(); crash = f'{d}/{ID}/crash.log'; n = log.count('script: ')
    wrong = rc != 0 or re.search('ERROR: |runtime error', out) or (os.path.exists(crash) and os.path.getsize(crash))
    rec = f'{d}/{ID}/records.conf'
    print('FAILED' if wrong else 'ok    ', f'seed {seed}: ended with {rc} after {n} steps;', ' '.join(l.strip() for l in open(rec) if not re.match(r'level\d=0 0 0', l)) if os.path.exists(rec) else 'no game ended', d if wrong else '')
    if wrong: bad += 1; print(out[-3000:])
sys.exit(bad > 0)
