#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p simulator/build reports
if [ -x .tools/host/usr/bin/cc ];then CC="$PWD/.tools/host/usr/bin/cc";fi
export LD_LIBRARY_PATH="$PWD/.tools/host/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
D=firmware/main/orbit
# Use the firmware storage functions verbatim with host fault injection.
sed -n '/^static const char \*const slots/,/^static void battery_task/{ /^static void battery_task/!p; }' "$D/device.c" >simulator/build/storage_under_test.inc
"${CC:-cc}" -O1 -g -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -I"$D" -Wno-unused-parameter -Isimulator/build tests/storage.c "$D"/{game,boards}.c -lm -o simulator/build/storage
simulator/build/storage | tee reports/storage.log
"${CC:-cc}" -O1 -g -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -I"$D" tests/expansion.c "$D"/{game,boards,render}.c -lm -o simulator/build/expansion
simulator/build/expansion | tee reports/expansion.log
/usr/bin/python3 tools/gallery.py
