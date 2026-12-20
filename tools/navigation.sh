#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p reports simulator/build
if [ -x .tools/host/usr/bin/cc ];then CC="$PWD/.tools/host/usr/bin/cc";fi
D=firmware/main/orbit
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -I"$D" tests/navigation.c "$D"/{game,boards,render,music}.c -lm -o simulator/build/navigation
simulator/build/navigation | ffmpeg -v error -y -f rawvideo -pixel_format rgb565be -s 240x320 -r 25 -i - -vf scale=480:640:flags=neighbor -pix_fmt yuv420p -c:v libx264 -preset fast -crf 14 simulator/build/navigation.mp4
ffmpeg -v error -y -i simulator/build/navigation.mp4 -f s16le -ar 16000 -ac 1 -i simulator/build/navigation.pcm -c:v copy -c:a aac -b:a 72k -movflags +faststart reports/Navigation.mp4
ffprobe -v error -show_entries stream=codec_name,width,height,duration,nb_frames -of compact reports/Navigation.mp4
