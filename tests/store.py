#!/usr/bin/env python3
"""The Store's own package manager with packaging/store's entry and the bundle, in a made-up system; nothing leaves this computer.
python3 -I tests/store.py <BananaLinux checkout> <ROCKNIXDS checkout with BananaOS's patches> <bundle.zip>"""
import hashlib, json, os, re, shutil, subprocess, sys, tempfile, zipfile
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
bl, rs, bundle = sys.argv[1:]
E = json.load(open(here + '/packaging/store/catalog-entry.json')); ID, APP = E['id'], E['name']
V = re.search(r'-(\d+\.\d+\.\d+)-', os.path.basename(bundle))[1]
bad = n = 0
def check(what, ok):
    global bad, n
    n += 1
    if not ok: bad += 1
    print('ok     ' if ok else 'FAILED ', what)

class System:
    def __init__(s, device, version='0.8.1'):
        s.t = tempfile.mkdtemp(); s.root = s.t + '/root'; s.share = s.t + '/share'
        for d in ('/etc/banana', '/data/roms/ports', '/data/store/tiles', '/data/home/.config/' + ID): os.makedirs(s.root + d)
        open(s.root + '/etc/banana/version', 'w').write(version + '\n')
        s.conf = s.root + f'/data/home/.config/{ID}/settings.conf'; open(s.conf, 'w').write('theme=light\n')
        shutil.copytree(bl + '/store/apps', s.share + '/apps'); shutil.copy(rs + '/store/device/rocknixds-store', s.share)
        os.makedirs(s.share + '/apps/' + ID, exist_ok=True)
        for f in [E['icon'], *E['screenshots']]: shutil.copy(here + '/packaging/store/' + os.path.basename(f), s.share + '/' + f)
        c = json.load(open(bl + '/store/catalog.json')); c['apps'] = [a for a in c['apps'] if a['id'] != ID] + [E]
        json.dump(c, open(s.share + '/catalog.json', 'w'))
        s.app = s.root + '/data/store/apps/' + ID; s.tile = s.root + f'/data/store/tiles/{APP}.sh'
        s.env = dict(os.environ, RNDS_STORE_PLATFORM='banana', RNDS_STORE_ROOT=s.root, RNDS_STORE_DEVICE=device, RNDS_STORE_MAIN_CATALOG=f'file://{s.t}/nowhere/catalog.json',
            RNDS_STORE_API=f'file://{s.t}/api/{{repo}}.json', RNDS_STORE_DOWNLOAD=f'file://{s.t}/dl/{{tag}}/{{asset}}')
        s.env.pop('RNDS_STORE_DATA', None)
    def release(s, v=V, damaged=False):
        name = E['release']['asset'].replace('{version}', v); d = f'{s.t}/dl/v{v}'; os.makedirs(d, exist_ok=True)
        if v == V: shutil.copy(bundle, f'{d}/{name}')
        else:
            with zipfile.ZipFile(bundle) as a, zipfile.ZipFile(f'{d}/{name}', 'w') as b:
                for i in a.infolist(): b.writestr(i, (v + '\n').encode() if i.filename == APP + '/VERSION' else a.read(i))
        sha = hashlib.sha256(open(f'{d}/{name}', 'rb').read()).hexdigest()
        if damaged: open(f'{d}/{name}', 'r+b').write(b'damaged')
        api = s.t + '/api/' + E['release']['github'] + '.json'; os.makedirs(os.path.dirname(api), exist_ok=True)
        json.dump([{'tag_name': 'v' + v, 'body': 'News', 'assets': [{'name': name, 'size': os.path.getsize(f'{d}/{name}'), 'digest': 'sha256:' + sha}]}], open(api, 'w'))
        s.run('refresh')
    def run(s, *a): return subprocess.run([sys.executable, s.share + '/rocknixds-store', *a], env=s.env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True).stdout.strip()
    def row(s): return next((r.split('\t') for r in s.run('list').splitlines() if r.startswith(f'APP\t{ID}\t')), [])
    def last(s, *a): return (s.run(*a).splitlines() or [''])[-1]
    def version(s): return open(s.app + '/VERSION').read().strip() if os.path.exists(s.app + '/VERSION') else ''

def same(s):
    with zipfile.ZipFile(bundle) as z: want = {i.filename[len(APP) + 1:]: z.read(i) for i in z.infolist() if i.filename.startswith(APP + '/') and not i.is_dir()}
    have = {os.path.relpath(os.path.join(d, f), s.app): open(os.path.join(d, f), 'rb').read() for d, _, fs in os.walk(s.app) for f in fs}
    return all(have.get(k) == v for k, v in want.items()), sorted(set(have) - set(want))

for device in E['devices']:
    s = System(device); s.release(); r = s.row()
    check(device + ': offered', 'install' in r)
    check(device + ': installs', s.last('install', ID) == 'DONE ' + V)
    ok, more = same(s); check(f'{device}: every file as in the bundle (beside them: {more})', ok)
    check(device + ': what has to run can', all(os.access(f'{s.app}/{f}', os.X_OK) for f in E['package']['executable']))
    check(device + ': the tile starts it', f'{s.app}/launch.sh' in open(s.tile).read())
    g = open(s.root + '/data/store/tiles/gamelist.xml').read(); m = re.search(r'<image>\./(images/' + ID + r'[^<]*)</image>', g)
    check(device + ': the tile has the logo', bool(m) and open(s.root + '/data/store/tiles/' + m[1], 'rb').read() == open(here + '/packaging/tile.png', 'rb').read())
    check(device + ': shown as installed', s.row()[5:8] == [V, V, 'installed'])
    check(device + ': removed', s.last('remove', ID).endswith('DONE') and not os.path.exists(s.app) and not os.path.exists(s.tile))
    check(device + ': the settings stay', open(s.conf).read() == 'theme=light\n')
    shutil.rmtree(s.t)

s = System('rgds'); s.release('0.0.9'); s.run('install', ID); check('an older one', s.version() == '0.0.9')
s.release(); check('its update is seen', s.row()[7:8] == ['update']); check('and put in', s.last('update', ID) == 'DONE ' + V or s.last('install', ID) == 'DONE ' + V); check('it is the new one', s.version() == V and same(s)[0])
s.release('0.9.0'); open(s.app + '/VERSION', 'w').write('0.9.0\n'); check('updated by the app itself: the Store shows that', s.row()[5:8] == ['0.9.0', '0.9.0', 'installed']); shutil.rmtree(s.t)

s = System('rgds'); s.release()    # a copy put there by hand, as on the developer's handheld
with zipfile.ZipFile(bundle) as z: z.extractall(s.t + '/x')
os.makedirs(os.path.dirname(s.app), exist_ok=True); shutil.move(f'{s.t}/x/{APP}', s.app); open(s.tile, 'w').write('#!/bin/sh\n')
check('put in by hand: known as installed', s.row()[7:8] == ['installed']); check('and the Store can put its own over it, if asked for that version', s.last('install', ID, '--version', V) == 'DONE ' + V and s.app in open(s.tile).read()); shutil.rmtree(s.t)

s = System('rgds'); s.release(damaged=True); o = s.last('install', ID); check('a damaged download is refused: ' + o, not o.startswith('DONE') and not os.path.exists(s.app + '/bin')); shutil.rmtree(s.t)
s = System('rgds', '0.8.0'); s.release(); o = s.last('install', ID); check('BananaOS 0.8.0 is refused: ' + o, not o.startswith('DONE') and not os.path.exists(s.app + '/bin')); shutil.rmtree(s.t)
print(f'{n} checks, {bad} failed'); sys.exit(bad > 0)
