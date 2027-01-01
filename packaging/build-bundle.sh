#!/bin/bash
# The handheld's build (one for the RG DS and the RG DS Plus) as a zip, for the card's roms/ports by hand.
# Run in WSL/Ubuntu 24.04 after tools/setup-build.sh:   bash packaging/build-bundle.sh
# Out: dist/<App>-<version>-aarch64.zip, and dist/symbols/<app>-<version> (unstripped, to read a crash.log with)
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; cd "$HERE"
. packaging/names.sh
ENV_DIR="${ENV_DIR:-$HOME/.cache/banana-twelve}"; export ENV_DIR
T=aarch64-linux-gnu
mkdir -p "$ENV_DIR/log"
python3 -I tools/check-lang.py > "$ENV_DIR/log/lang.log" || { cat "$ENV_DIR/log/lang.log" >&2; echo "translations not whole: no bundle made" >&2; exit 1; }
bash tools/wsl-build.sh arm64 all > "$ENV_DIR/log/bundle.log" 2>&1 || { grep -E 'error|\*\*\*' -A3 "$ENV_DIR/log/bundle.log" | head -40; echo "build failed: no bundle made" >&2; exit 1; }

VERSION=$(cat VERSION)
OUT="$ENV_DIR/bundle"; B="$OUT/$APP"; S="$B/share/$APP_ID"
rm -rf "$OUT"; mkdir -p "$B/bin" "$S/fonts" "$S/licenses" "$S/pieces" "$S/faces" "$S/puzzles" "$S/icons" "$S/logo" "$OUT/media/box" dist/symbols
$T-strip --strip-unneeded -o "$B/bin/$APP_ID" "$ENV_DIR/obj-arm64/$APP_ID"
cp "$ENV_DIR/obj-arm64/$APP_ID" "dist/symbols/$APP_ID-$VERSION"
# BananaOS has no fonts
cp assets/fonts/*.ttf assets/fonts/*.otf "$ENV_DIR/fonts/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc" "$S/fonts/"
cp -r assets/lang "$S/"
cp assets/icons/*.png "$S/icons/"; cp assets/logo/*.png "$S/logo/"; cp packaging/tile.png "$S/"; cp packaging/tile.png "$OUT/media/box/$APP.png"; cp assets/pieces/*.png "$S/pieces/"; cp assets/faces/*.png "$S/faces/"; cp assets/puzzles/puzzles.txt "$S/puzzles/"
cp packaging/licenses/* third_party/LICENSE-* "$S/licenses/"
cp LICENSE "$S/licenses/GPL-3.0.txt"
cp "$ENV_DIR/fonts/usr/share/doc/fonts-noto-cjk/copyright" "$S/licenses/NotoSansCJK.txt"
cp packaging/launch.sh packaging/run.sh packaging/put.sh packaging/names.sh "$B/"; echo "$VERSION" > "$B/VERSION"
printf '#!/bin/bash\n# %s on BananaOS'"'"'s Ports shelf: roms/ports/%s.sh, beside the %s folder.\nexec bash "$(cd "$(dirname "$0")" && pwd)/%s/launch.sh" "$@"\n' "$APP" "$APP" "$APP" "$APP" > "$OUT/$APP.sh"

# nothing of the computer it's built on goes along
if grep -rlF "$HOME" "$OUT" >&2; then echo "the files above name $HOME: no bundle made" >&2; exit 1; fi

# what the handheld must have: only BananaOS's own libraries, and nothing newer than its glibc 2.41 and GCC 14's libstdc++
python3 -I - "$B/bin/$APP_ID" $T <<'P'
import re, subprocess, sys
f, t = sys.argv[1:]
system = re.compile(r'(ld-linux-aarch64|libc|libm|libstdc\+\+|libgcc_s|libSDL2-2\.0|libSDL2_ttf-2\.0|libcurl)\.so')
limit = {'GLIBC': (2, 41), 'GLIBCXX': (3, 4, 33), 'CXXABI': (1, 3, 15), 'GCC': (14,)}
top, bad = {}, []
d = subprocess.run([t + '-readelf', '-dVW', f], capture_output=True, text=True, check=True).stdout
for n in re.findall(r'NEEDED.*\[(.*?)\]', d):
    if not system.match(n): bad.append(f'needs {n}')
for name, v in re.findall(r'Name: ([A-Z]+)_([\d.]+)', d):
    n = tuple(map(int, v.split('.')))
    top[name] = max(top.get(name, (0,)), n)
    if name not in limit or n > limit[name]: bad.append(f'needs {name}_{v}')
if 'APP_TEST_' in open(f, 'rb').read().decode('latin1'): bad.append('has the hooks for tests in it')
print('newest needed:', ', '.join(f"{k} {'.'.join(map(str, v))}" for k, v in sorted(top.items())))
if bad: sys.exit('not for BananaOS: ' + '; '.join(bad))
P

# (the GPL: whoever is given the app must be able to get the source of this very version)
if [ -n "$REPOSITORY" ]; then echo "The source of this version: https://github.com/$REPOSITORY , tag v$VERSION" >> "$S/licenses/THIRD-PARTY.txt"
else echo "note: REPOSITORY in packaging/names.sh is empty, so the bundle doesn't say where its source is: for your own handhelds only"; fi

# (python's zip: no zip program needed, and the execute bits are set here whatever disk this is on)
python3 -I - "$OUT" "$HERE/dist/$APP-$VERSION-aarch64.zip" <<'P'
import hashlib, os, sys, time, zipfile
out, dest = sys.argv[1:]
with zipfile.ZipFile(dest + '.new', 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for d, dirs, files in os.walk(out):
        dirs.sort()
        for f in sorted(files):
            p = os.path.join(d, f)
            i = zipfile.ZipInfo(os.path.relpath(p, out).replace(os.sep, '/'), time.localtime()[:6])
            i.create_system, i.compress_type = 3, zipfile.ZIP_DEFLATED
            i.external_attr = (0o100755 if f.endswith('.sh') or '/bin/' in p else 0o100644) << 16
            z.writestr(i, open(p, 'rb').read())
os.replace(dest + '.new', dest)
print(os.path.basename(dest), f'{os.path.getsize(dest) / 1e6:.1f} MB, sha256', hashlib.sha256(open(dest, 'rb').read()).hexdigest())
P
