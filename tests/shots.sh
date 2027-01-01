#!/bin/bash
# Runs the app by scripts of steps, at both handhelds' sizes at once, and keeps pictures of its panels:
#   tests/shots.sh <out folder> <language> <script in tests/scripts>...      (SIZES=640x480: that one alone)
# It uses the copy that tools/wsl-build.sh has built. tests/seeds/<script>.<match.save|records.conf|settings.conf> are there before it starts.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; OUT="$1" L="$2"; shift 2
. "$HERE/packaging/names.sh"
ENV_DIR="${ENV_DIR:-$HOME/.cache/banana-twelve}"; TREE="$ENV_DIR/tree"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
pids=() names=()
: > "$T/no-wifi"	# (nothing is looked for on GitHub)
for name in "$@"; do for size in ${SIZES:-640x480 1024x768}; do
	d="$T/$name/$size"; o="$OUT/$name/$size"; mkdir -p "$d/$APP_ID" "$o"
	for f in match.save records.conf settings.conf; do [ ! -f "$HERE/tests/seeds/$name.$f" ] || cp "$HERE/tests/seeds/$name.$f" "$d/$APP_ID/$f"; done
	printf 'text=%s\n' "$L" >> "$d/$APP_ID/settings.conf"
	# (the pictures go to Linux's own disk first: writing them over /mnt would hold the app up)
	(mkdir -p "$d/shots"; rc=0
	SDL_VIDEODRIVER="${DRIVER:-offscreen}" SDL_AUDIODRIVER=dummy XDG_CONFIG_HOME="$d" APP_TEST_SEED=7 APP_TEST_ADDRESS="$T/no-wifi" APP_PANEL=$size APP_SCRIPT="$HERE/tests/scripts/$name.txt" APP_SHOTS="$d/shots" \
		timeout 55 bash "$TREE/tools/wsl-run.sh" app > "$o/out.txt" 2>&1 || rc=$?
	cp "$d"/shots/* "$o/" 2>/dev/null || true; cp "$d/$APP_ID"/* "$o/" 2>/dev/null || true; exit $rc) & pids+=($!) names+=("$name $size")
done; done
bad=0
for i in "${!pids[@]}"; do wait "${pids[$i]}" || { echo "${names[$i]} ended with $?"; bad=1; }; done
exit $bad
