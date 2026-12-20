#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -x .tools/host/usr/bin/cc ]; then CC="$PWD/.tools/host/usr/bin/cc"; fi
mkdir -p simulator/build reports
D=firmware/main/orbit
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -DCAPTURE -I"$D" tests/manual.c "$D"/{game,boards,render,music}.c -lm -o simulator/build/tour
simulator/build/tour 2>reports/tour.log | ffmpeg -loglevel error -y -f rawvideo -pixel_format rgb565be -s 240x320 -r 50 -i - -vf scale=480:640:flags=neighbor -pix_fmt yuv420p -c:v libx264 -threads 5 -preset veryfast -crf 16 simulator/build/tour.mp4
ffmpeg -loglevel error -y -i simulator/build/tour.mp4 -f s16le -ar 16000 -ac 1 -i simulator/build/tour.pcm -c:v copy -c:a aac -b:a 72k -movflags +faststart reports/Tour.mp4
ffprobe -v error -show_entries stream=codec_name,width,height,duration,nb_frames -of compact reports/Tour.mp4 | tee -a reports/tour.log
