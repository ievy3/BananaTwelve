#!/bin/bash
# Builds in a copy inside WSL's own file system, many times faster than over /mnt: tools/wsl-build.sh [amd64|arm64] [make's targets]
set -eo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; ENV_DIR="${ENV_DIR:-$HOME/.cache/banana-twelve}"; ARCH="${1:-amd64}"; shift || true
mkdir -p "$ENV_DIR/tree"
rsync -a --delete --exclude /dist --exclude /.git "$HERE/" "$ENV_DIR/tree/"
cd "$ENV_DIR/tree"
[ ! -d "$HERE/.git" ] || export COMMIT="$(git -C "$HERE" describe --always --dirty --exclude='*' 2>/dev/null || echo local)"
make -s -j"${JOBS:-10}" ARCH="$ARCH" ${COMMIT:+COMMIT="$COMMIT"} "$@"
