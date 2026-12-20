#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p simulator/build reports
if [ -x .tools/host/usr/bin/cc ]; then CC="$PWD/.tools/host/usr/bin/cc";fi
export LD_LIBRARY_PATH="$PWD/.tools/host/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
D=firmware/main/orbit
"${CC:-cc}" -O1 -g -std=c11 -Wall -Wextra -Werror -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -I"$D" tests/review.c "$D"/{game,boards,render}.c -lm -o simulator/build/review
simulator/build/review | tee reports/review.log
"${CC:-cc}" -O2 -std=c11 -Wall -Wextra -Werror -I"$D" tests/reaction.c "$D"/{game,boards}.c -lm -o simulator/build/reaction
simulator/build/reaction | tee reports/reaction.log
"${CC:-cc}" -O2 -Wall -Wextra -Werror -std=c11 -DSAMPLE_BASE=913731u -I"$D" tests/reaction.c "$D"/{game,boards}.c -lm -o simulator/build/holdout
simulator/build/holdout | tee reports/holdout.log
python3 tests/artwork.py | tee reports/artwork.log
/usr/bin/python3 tools/gallery.py
