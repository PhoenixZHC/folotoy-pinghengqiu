#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p simulator/build reports
if [ -x .tools/host/usr/bin/cc ];then CC="$PWD/.tools/host/usr/bin/cc";fi
export LD_LIBRARY_PATH="$PWD/.tools/host/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
D=firmware/main/orbit
sed -n '/^static void motion_task(/,/^static void audio_task(/{ /^static void audio_task(/!p; }' "$D/device.c" > simulator/build/motion_under_test.inc
"${CC:-cc}" -O1 -g -std=c11 -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=all -I"$D" -Isimulator/build tests/motion_check.c "$D"/{game,boards,render,music}.c -lm -o simulator/build/motion_check
simulator/build/motion_check | tee reports/motion_check.log
/usr/bin/python3 tools/gallery.py
