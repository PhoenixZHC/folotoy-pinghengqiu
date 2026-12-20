#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [ "${1:-}" = "--test" ]; then
    mkdir -p simulator/build
    export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
fi
exec ./simulator/orbit "$@"
