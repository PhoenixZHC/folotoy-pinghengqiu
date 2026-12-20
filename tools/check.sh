#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p reports simulator/build
if [ -x .tools/host/usr/bin/cc ]; then CC="$PWD/.tools/host/usr/bin/cc";fi
D=firmware/main/orbit
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -g -I"$D" -DSCREEN tests/play.c "$D"/{game,boards,render}.c -lm -o simulator/build/verify
simulator/build/verify >reports/play.log
cat reports/play.log
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -g -I"$D" tests/explore.c "$D"/{game,boards,render}.c -lm -o simulator/build/explore
simulator/build/explore >reports/explore.log
cat reports/explore.log
/usr/bin/python3 tools/gallery.py
