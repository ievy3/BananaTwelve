#!/bin/bash
# What the peels each side begins with do to the balance between first and second. The computer's fourth level plays itself
# from the real start; each line is its own games, so add them up: tools/balance.sh [games a line] [lines] [level]
cd "$(dirname "$0")/.."; O=~/.cache/banana-twelve/tools; mkdir -p $O
g++ -std=c++17 -O3 -march=native -Isrc -pthread -o $O/arena tools/arena.cpp src/ai/brain.cpp src/game/rules.cpp || exit 1
for k in $(seq 1 ${2:-2}); do for p in ${PAIRS:-00 11 12 20}; do (PEELS=$p FROM=$((k * 1000)) THREADS=1 $O/arena same ${1:-60} ${3:-4} | sed "s/^/begins with $p:  /") & done; done; wait
