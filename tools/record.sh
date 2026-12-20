#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -x .tools/host/usr/bin/cc ];then CC="$PWD/.tools/host/usr/bin/cc";fi
mkdir -p simulator/build reports
D=firmware/main/orbit
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -I"$D" tests/record.c "$D"/{game,boards,music,render}.c -lm -o simulator/build/record
simulator/build/record | ffmpeg -v error -y -f rawvideo -pixel_format rgb565be -s 240x320 -r 50 -i - -vf scale=480:640:flags=neighbor -pix_fmt yuv420p -c:v libx264 -preset fast -crf 15 simulator/build/record.mp4
ffmpeg -v error -y -i simulator/build/record.mp4 -f s16le -ar 16000 -ac 1 -i simulator/build/record.pcm -c:v copy -c:a aac -b:a 72k -movflags +faststart reports/Orbit.mp4
ffprobe -v error -show_entries stream=codec_name,width,height,duration,nb_frames -of compact reports/Orbit.mp4
# Close-up of the deliberately triggered pit at the end of the control reel.
ffmpeg -v error -y -sseof -1.4 -i reports/Orbit.mp4 -vf 'fps=15,crop=112:112:224:280,scale=168:168:flags=neighbor,tile=6x1' -frames:v 1 reports/fall.png
