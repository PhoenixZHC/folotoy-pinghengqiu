#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p simulator/build reports/frames
if [ -x .tools/host/usr/bin/cc ]; then CC="$PWD/.tools/host/usr/bin/cc";fi
export LD_LIBRARY_PATH="$PWD/.tools/host/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
D=firmware/main/orbit
"${CC:-cc}" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -I"$D" tests/tray.c "$D"/{game,boards,render}.c -lm -o simulator/build/tray
simulator/build/tray | tee reports/tray.log
ffmpeg -loglevel error -y -f rawvideo -pixel_format rgb565be -s 240x320 -r 50 -i simulator/build/tray.rgb565 -vf scale=480:640:flags=neighbor -pix_fmt yuv420p -c:v libx264 -preset fast -crf 14 -movflags +faststart reports/Tray.mp4
ffmpeg -loglevel error -y -i reports/Tray.mp4 -vf 'fps=16,scale=300:400:flags=lanczos,split[s0][s1];[s0]palettegen=max_colors=192[p];[s1][p]paletteuse=dither=bayer:bayer_scale=4' -loop 0 reports/Tray.gif
/usr/bin/python3 - <<'PY'
from PIL import Image
from pathlib import Path
import array
out=Image.new('RGB',(744,328),'#0b202a')
for i,name in enumerate(['west','level01','east']):
    a=array.array('H',Path('reports/frames/'+name+'.rgb565').read_bytes())
    a.byteswap()
    im=Image.new('RGB',(240,320))
    im.putdata([(((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31) for v in a])
    out.paste(im,(i*248+4,4))
out.save('reports/tilt.png')
PY
