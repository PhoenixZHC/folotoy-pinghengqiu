#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p simulator/build
D=firmware/main/orbit
h="$PWD/.tools/host/usr"
if [ -x "$h/bin/cc" ]; then
    CC="$h/bin/cc"
    libs=(-I"$h/include" -I"$h/include/x86_64-linux-gnu" -l:libSDL2-2.0.so.0)
else
    read -ra libs <<<"$(pkg-config --cflags --libs sdl2)"
fi
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$D" simulator/main.c "$D"/{boards,render,music,game}.c "${libs[@]}" -lm -o simulator/orbit
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy simulator/orbit --test
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy simulator/orbit --test --standard
