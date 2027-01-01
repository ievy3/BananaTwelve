#!/bin/bash
# Runs a program built for this computer with the private libraries: tools/wsl-run.sh [app|test-unit|puzzles] [args]
ENV_DIR="${ENV_DIR:-$HOME/.cache/banana-twelve}"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/packaging/names.sh"
P="${1:-app}"; shift
[ "$P" != app ] || P="$APP_ID"
export APP_ASSETS="${APP_ASSETS:-$HERE/assets}"
export APP_FONTS="${APP_FONTS:-$ENV_DIR/fontdir}"
# (the fonts of the bundle, in one folder)
mkdir -p "$ENV_DIR/fontdir"
ln -sf "$ENV_DIR/fonts/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc" "$HERE"/assets/fonts/* "$ENV_DIR/fontdir/"
export LD_LIBRARY_PATH="$ENV_DIR/amd64/usr/lib/x86_64-linux-gnu:$ENV_DIR/amd64/usr/lib/x86_64-linux-gnu/pulseaudio"
exec "$ENV_DIR/obj-${OBJ:-amd64}/$P" "$@"
