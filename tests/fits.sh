#!/bin/bash
# Does every line fit its place, in every language? Runs the scripts of steps in each, on the small panels, and says what was cut or
# made much smaller, and which lines no script has shown:   tests/fits.sh [language]...      (KEEP=<folder>: the pictures stay there)
cd "$(dirname "$0")/.."
L=("$@"); [ $# -gt 0 ] || { L=(en); for f in assets/lang/*.tsv; do f="${f##*/}"; L+=("${f%.tsv}"); done; }
OUT="${KEEP:-$(mktemp -d)}"; export SIZES=640x480 APP_TEST_SAID=1
SCRIPTS="rooms pages pages2 computer puzzle two fingers pictures review again last camp late"
[ -n "${ONLY_READ:-}" ] || for l in "${L[@]}"; do for s in $SCRIPTS; do echo "$l $s"; done; done | xargs -P "${RUNS:-14}" -L 1 bash -c 'bash tests/shots.sh "'"$OUT"'/$0" "$0" "$1" || echo "$0 $1 failed"'
for l in "${L[@]}"; do
	echo "== $l"
	for s in $SCRIPTS; do grep -q "said: " "$OUT/$l/$s/640x480/log.txt" || echo "$s: nothing was noted"; done
	cat "$OUT/$l"/*/640x480/log.txt | grep -oE "(cut|small): .*" | sort -u
done
cat "$OUT"/*/*/640x480/log.txt | grep -oP "said: \K.*" | sort -u > "$OUT/said"
echo "== never shown"; python3 tools/check-lang.py --list | sort -u | comm -23 - "$OUT/said"
