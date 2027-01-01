#!/usr/bin/env python3
"""The app updating itself, start to end: a stand-in GitHub with a small zip, the whole app (no window), and packaging's scripts.
python3 -I tests/update.py [part...]   (WSL; the parts run at the same time, some 20 s). SHOTS=<folder>: keeps pictures"""
import hashlib, http.server, io, json, os, re, subprocess, sys, tempfile, threading, time, zipfile
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
names = open(here + '/packaging/names.sh').read()
APP, ID = (re.search(rf'^{k}=(\w+)', names, re.M)[1] for k in ('APP', 'APP_ID'))
NOW = open(here + '/VERSION').read().strip()

def bundle(version, leave=()):
    b = io.BytesIO()
    with zipfile.ZipFile(b, 'w', zipfile.ZIP_DEFLATED) as z:
        for f, s in {'VERSION': version + '\n', f'bin/{ID}': 'new program\n', 'run.sh': '#!/bin/bash\necho runs the new one\n', 'share/x': os.urandom(400000),
            **{n: open(f'{here}/packaging/{n}').read() for n in ('launch.sh', 'put.sh', 'names.sh')}}.items():
            if f not in leave: z.writestr(f'{APP}/{f}', s)
    return b.getvalue()

class Part:
    def __init__(p, name, steps, version='99.0.1', auto=True, zip=None, sha=None, cuts=0, status=200, shelf=True):
        p.name, p.bad, p.n, p.cuts, p.asked = name, 0, 0, cuts, []
        z = zip if zip is not None else bundle(version)
        class Server(http.server.BaseHTTPRequestHandler):
            protocol_version = 'HTTP/1.1'
            def log_message(*a): pass
            def do_GET(s):
                if s.path.startswith('/repos/some/where/releases/latest'):
                    p.asked.append('latest')
                    body = json.dumps({'tag_name': 'v' + version, 'draft': False, 'prerelease': False, 'assets': [{'name': f'{APP}-{version}-aarch64.zip', 'size': len(z),
                        'digest': 'sha256:' + (sha or hashlib.sha256(z).hexdigest()), 'browser_download_url': f'http://127.0.0.1:{p.port}/zip'}]}).encode()
                    s.send_response(status); s.send_header('Content-Length', len(body)); s.end_headers(); s.wfile.write(body)
                elif s.path == '/zip':
                    r = re.match(r'bytes=(\d+)-', s.headers.get('Range') or ''); at = int(r[1]) if r else 0
                    p.asked.append(at)
                    s.send_response(206 if r else 200); s.send_header('Content-Length', len(z) - at)
                    if r: s.send_header('Content-Range', f'bytes {at}-{len(z) - 1}/{len(z)}')
                    s.end_headers()
                    if p.cuts: p.cuts -= 1; s.wfile.write(z[at:at + 100000]); s.wfile.flush(); s.close_connection = True
                    else: s.wfile.write(z[at:])
                else: s.send_response(404); s.send_header('Content-Length', 0); s.end_headers()
        p.server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Server); p.port = p.server.server_port
        threading.Thread(target=p.server.serve_forever, daemon=True).start()
        p.t = tempfile.mkdtemp(); p.state = f'{p.t}/{ID}'; os.mkdir(p.state)
        open(p.state + '/settings.conf', 'w').write(f'text={"ko" if os.environ.get("SHOTS") else "en"}\nupdates={"on" if auto else "off"}\n')
        p.d = f'{p.t}/shelf/{APP}'; os.makedirs(p.d + '/bin'); os.makedirs(p.d + '/share')
        for f, s in {'VERSION': NOW + '\n', f'bin/{ID}': 'old program\n', 'share/old': 'x', 'run.sh': 'echo runs the old one\n', **{n: open(f'{here}/packaging/{n}').read() for n in ('launch.sh', 'put.sh', 'names.sh')}}.items(): open(f'{p.d}/{f}', 'w').write(s)
        if not shelf: os.remove(p.d + '/launch.sh')
        open(p.t + '/address', 'w').write('127.0.0.9\n')
        open(p.t + '/script', 'w').write('wait 300\n' + steps + '\nwait 86400000\n')
        shots = os.environ.get('SHOTS', p.t) + '/' + name; os.makedirs(shots, exist_ok=True)
        p.app = subprocess.Popen(['bash', here + '/tools/wsl-run.sh', 'app'], stdout=open(p.t + '/out', 'w'), stderr=subprocess.STDOUT, env=dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', XDG_CONFIG_HOME=p.t,
            APP_TEST_API=f'http://127.0.0.1:{p.port}', APP_TEST_ADDRESS=p.t + '/address', APP_TEST_REPOSITORY='some/where', APP_TEST_PROGRAM=p.d + '/bin/', APP_SCRIPT=p.t + '/script', APP_SHOTS=shots))
    def check(p, what, ok):
        p.n += 1
        if not ok: p.bad += 1; print('FAILED ', p.name + ':', what, flush=True)
        return ok
    def log(p): return open(p.state + '/log.txt').read() if os.path.exists(p.state + '/log.txt') else ''
    def until(p, what, f, seconds=15):
        t = time.time()
        while time.time() - t < seconds:
            if f(): return p.check(what, True)
            time.sleep(.05)
        return p.check(what, False)
    ready = lambda p: os.path.exists(p.d + '/.update/ready')
    def starts(p): return subprocess.run(['bash', p.d + '/launch.sh'], capture_output=True, text=True).stdout
    def end(p):
        if p.app.poll() is None: p.app.terminate(); p.check('ends', p.app.wait(15) == 0)
        p.server.shutdown()
        p.check('no sanitizer', not re.search('ERROR: |runtime error', open(p.t + '/out').read()))
        if p.bad: print('---', p.name, p.asked, '\n', p.log()[-3000:], open(p.t + '/out').read()[-1500:])

ABOUT = 'page about\nwait 400\n'
def itself():    # looked for, fetched, put in place at the next start
    p = Part('itself', 'wait 9000\nshot toast', cuts=2)
    p.until('ready', p.ready); p.check('nothing changed yet', open(p.d + '/VERSION').read().strip() == NOW)
    p.check('taken up where it was cut', p.asked[0] == 'latest' and p.asked[1] == 0 and len(p.asked) == 4 and p.asked[2] > 0 and p.asked[3] > p.asked[2])
    time.sleep(1.5); p.end()
    said = p.starts(); p.check('the next start: ' + said, 'is in place' in said and 'runs the new one' in said)
    p.check('all of it', open(p.d + '/VERSION').read() == '99.0.1\n' and open(f'{p.d}/bin/{ID}').read() == 'new program\n' and not os.path.exists(p.d + '/share/old') and not os.path.exists(p.d + '/.update'))
    p.check('and once only', p.starts() == 'runs the new one\n'); return p
def asked():    # by hand: looked for, downloaded, restarted
    p = Part('asked', ABOUT + 'shot about\ntap 300 110\nawait found\nwait 200\nshot found\ntap 300 110\nawait ready\nwait 200\nshot ready\ntap 300 110', auto=False)
    p.until('ended to begin again', lambda: p.app.poll() is not None, 40); p.check(f'with 75, not {p.app.poll()}', p.app.poll() == 75)
    p.check('ready', p.ready()); p.check('once', p.asked == ['latest', 0]); p.end(); return p
def off(): p = Part('off', 'wait 100', auto=False); time.sleep(9); p.check('nothing is asked', not p.asked); p.end(); return p
def newest():
    p = Part('newest', 'wait 100', version=NOW); p.until('looked', lambda: 'is the latest' in p.log()); time.sleep(.5); p.check('nothing fetched', p.asked == ['latest'] and not p.ready()); p.end(); return p
def damaged():
    p = Part('damaged', ABOUT + 'wait 9000\nshot failed', sha='0' * 64); p.until('refused', lambda: 'update: damaged' in p.log()); time.sleep(3); p.check('nothing left', not os.path.exists(p.d + '/.update'))
    p.end(); p.check('the old one runs', p.starts() == 'runs the old one\n'); return p
def lacking():
    p = Part('lacking', 'wait 100', zip=bundle('99.0.1', leave=('put.sh',))); p.until('refused', lambda: 'update: unpack' in p.log()); p.check('nothing left', not os.path.exists(p.d + '/.update')); p.end(); return p
def busy(): p = Part('busy', ABOUT + 'tap 300 110\nwait 900\nshot refused', auto=False, status=503); p.until('said', lambda: 'GitHub: 503' in p.log()); time.sleep(1); p.end(); return p
def elsewhere(): p = Part('elsewhere', ABOUT + 'shot no', shelf=False); time.sleep(8); p.check('nothing is asked', not p.asked); p.end(); return p

PARTS = [itself, asked, off, newest, damaged, lacking, busy, elsewhere]
bad = []
def run(f):
    p = f(); print(f'{p.name}: {p.n} checks, {p.bad} failed', flush=True); bad.append(p.bad)
threads = [threading.Thread(target=run, args=(f,)) for f in PARTS if not sys.argv[1:] or f.__name__ in sys.argv[1:]]
for t in threads: t.start()
for t in threads: t.join()
sys.exit(any(bad) or len(bad) != len(threads))
