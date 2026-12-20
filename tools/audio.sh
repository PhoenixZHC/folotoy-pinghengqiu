#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p simulator/build reports
if [ -x .tools/host/usr/bin/cc ];then CC="$PWD/.tools/host/usr/bin/cc";fi
export LD_LIBRARY_PATH="$PWD/.tools/host/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
D=firmware/main/orbit
"${CC:-cc}" -O1 -g -Wall -Wextra -Werror -std=c11 -I"$D" -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer tests/audio.c "$D"/{game,boards,music,render}.c -lm -o simulator/build/audio
simulator/build/audio | tee reports/audio.log
python3 - <<'PY'
import wave,pathlib
for name in ['score','cues']:
    pcm=pathlib.Path('simulator/build',name+'.pcm').read_bytes()
    with wave.open('reports/'+name+'.wav','wb') as f:
        f.setparams((1,2,16000,0,'NONE','none'));f.writeframes(pcm)
PY
ffmpeg -v error -y -f rawvideo -pixel_format rgb565be -s 240x320 -r 50 -i simulator/build/levels.rgb565 \
    -f s16le -ar 16000 -ac 1 -i simulator/build/levels.pcm -vf scale=480:640:flags=neighbor \
    -pix_fmt yuv420p -c:v libx264 -threads 3 -preset veryfast -crf 15 -c:a aac -b:a 72k -movflags +faststart reports/Levels.mp4
rm -f simulator/build/levels.rgb565
