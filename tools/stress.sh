#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p simulator/build reports
if [ -x .tools/host/usr/bin/cc ];then CC="$PWD/.tools/host/usr/bin/cc";fi
export LD_LIBRARY_PATH="$PWD/.tools/host/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
D=firmware/main/orbit
flags=(-O1 -g -Wall -Wextra -Werror -std=c11 -I"$D" -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
"${CC:-cc}" "${flags[@]}" tests/stress.c "$D"/{game,boards,music}.c -lm -o simulator/build/stress
simulator/build/stress | tee reports/stress.log
python3 - <<'PY'
import wave,pathlib
p=pathlib.Path('reports/music.pcm')
with wave.open("reports/observatory.wav","wb") as f:
    f.setparams((1,2,16000,0,'NONE','none'));f.writeframes(p.read_bytes())
p.unlink()
PY
"${CC:-cc}" "${flags[@]}" -DSCREEN tests/play.c "$D"/{game,boards,render}.c -lm -o simulator/build/asan
simulator/build/asan >reports/asan.log
tail -2 reports/asan.log
/usr/bin/python3 tools/gallery.py
"${CC:-cc}" "${flags[@]}" tests/fail_display.c "$D"/{game,boards,render}.c -lm -o simulator/build/dma
simulator/build/dma | tee reports/dma.log
"${CC:-cc}" "${flags[@]}" tests/handling.c "$D"/{game,boards}.c -lm -o simulator/build/handling
simulator/build/handling | tee reports/handling.log
"${CC:-cc}" "${flags[@]}" tests/manual.c "$D"/{game,boards}.c -lm -o simulator/build/manual
simulator/build/manual 2>&1 | tee reports/manual.log
"${CC:-cc}" "${flags[@]}" -DKEYBOARD tests/manual.c "$D"/{game,boards}.c -lm -o simulator/build/keyboard
simulator/build/keyboard 2>&1 | tee reports/keyboard.log
"${CC:-cc}" "${flags[@]}" tests/explore.c "$D"/{game,boards,render}.c -lm -o simulator/build/explore
simulator/build/explore | tee reports/explore.log
/usr/bin/python3 tools/gallery.py
