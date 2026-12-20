#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p simulator/build reports
if [ -x .tools/host/usr/bin/cc ];then CC="$PWD/.tools/host/usr/bin/cc";fi
D=firmware/main/orbit
"${CC:-cc}" -O2 -Wall -Wextra -Werror -std=c11 -I"$D" tests/trials.c "$D"/{game,boards,render,music}.c -lm -o simulator/build/trials
simulator/build/trials | tee reports/trials.log
/usr/bin/python3 tools/gallery.py
