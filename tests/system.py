#!/usr/bin/env python3
"""Does the app take BananaOS's own settings? For each language BananaOS has: the app, which nobody has told a language, starts in it.
And its sounds: heard as the menu's are (on, quiet, off), unless the app's own setting says otherwise. What's played is written to a
file by SDL instead of a speaker, so this listens to it.    python3 -I tests/system.py     (after tools/wsl-build.sh, in Linux)"""
import array, glob, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TREE = os.path.join(os.environ.get('ENV_DIR', os.path.expanduser('~/.cache/banana-twelve')), 'tree')
ID = re.search(r'APP_ID=(\w+)', open(HERE + '/packaging/names.sh').read())[1]
n = bad = 0
def check(what, ok, more=''):
    global n, bad
    n += 1; bad += not ok
    print('ok     ' if ok else 'FAILED ', what, '' if ok else more)
def run(system, own='', steps='wait 500\npress Down\nwait 400\npress Down\nwait 400\npage settings\nwait 300\nquit\n'):
    """starts the app on a card with these settings of BananaOS's: its log, how loud its loudest sound was, its settings after"""
    d = tempfile.mkdtemp()
    os.makedirs(f'{d}/{ID}')
    open(f'{d}/system.conf', 'w').write(system)
    open(f'{d}/steps', 'w').write(steps)
    open(f'{d}/no-wifi', 'w').close()
    if own: open(f'{d}/{ID}/settings.conf', 'w').write(own)
    env = {**os.environ, 'SDL_VIDEODRIVER': 'offscreen', 'SDL_AUDIODRIVER': 'disk', 'SDL_DISKAUDIOFILE': f'{d}/heard.raw', 'XDG_CONFIG_HOME': d, 'APP_TEST_SYSTEM': f'{d}/system.conf',
           'APP_TEST_ADDRESS': f'{d}/no-wifi', 'APP_PANEL': '640x480', 'APP_SCRIPT': f'{d}/steps', 'APP_SHOTS': d}
    rc = subprocess.run(['bash', TREE + '/tools/wsl-run.sh', 'app'], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=50).returncode
    log = open(f'{d}/{ID}/log.txt', encoding='utf8').read()
    heard = array.array('h')
    if os.path.exists(f'{d}/heard.raw'):
        raw = open(f'{d}/heard.raw', 'rb').read()
        heard.frombytes(raw[:len(raw) // 2 * 2])
    return rc, log, max((abs(x) for x in heard), default=0)
def language(log):
    m = re.findall(r'language: (\S+), (\d+) lines', log)
    return (m[-1][0], int(m[-1][1])) if m else ('en', 0)

# BananaOS's ui/assets/lang, and English, and Korean, which a card can have been given
LANGUAGES = ['en', 'de', 'es', 'fi', 'it', 'pt-br', 'ru', 'zh-cn', 'zh-hant', 'ko']
lines = len([l for l in open(HERE + '/assets/lang/ko.tsv', encoding='utf8') if l.strip() and l[0] != '#'])
jobs = {f'language {c}': (f'language = {c}\n',) for c in LANGUAGES}
jobs |= {'quoted': ('# a note\nlanguage = "de"\n',), 'not there': ('language = tlh\n',), 'none set': ('',), 'the own one goes first': ('language = de\n', 'text=ko\n'),
         'on': ('sounds = on\n',), 'quiet': ('sounds = quiet\n',), 'off': ('sounds = off\n',), 'own on': ('sounds = off\n', 'sounds=on\n'), 'own off': ('sounds = on\n', 'sounds=off\n'), 'no sound set': ('',)}
with ThreadPoolExecutor(8) as pool: got = dict(zip(jobs, pool.map(lambda j: run(*j), jobs.values())))
check('every run ended well', all(g[0] == 0 for g in got.values()), {k: g[0] for k, g in got.items() if g[0]})
for c in LANGUAGES: check(f'BananaOS in {c}: so is the app', language(got[f'language {c}'][1]) == (c, 0 if c == 'en' else lines), language(got[f'language {c}'][1]))
check('a quoted setting', language(got['quoted'][1])[0] == 'de')
check('a language the app lacks: English', language(got['not there'][1])[0] == 'en')
check('none set: English', language(got['none set'][1])[0] == 'en')
check("the app's own choice goes first", language(got['the own one goes first'][1])[0] == 'ko')
peak = {k: got[k][2] for k in ('on', 'quiet', 'off', 'own on', 'own off', 'no sound set')}
print('       loudest:', peak)
check("the menu's sounds on: the app's ticks are heard", peak['on'] > 500)
check('quiet: softer, and heard', 100 < peak['quiet'] < peak['on'] * .6)
check('off: nothing', peak['off'] == 0)
check('nothing set: on, as in BananaOS', peak['no sound set'] == peak['on'] or abs(peak['no sound set'] - peak['on']) < peak['on'] * .1)
check("off in the menu, on in the app: heard", peak['own on'] > 500)
check("on in the menu, off in the app: nothing", peak['own off'] == 0)
print(n, 'checks,', bad, 'failed')
sys.exit(bad > 0)
