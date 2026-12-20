#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p reports dist
tools/check.sh
tools/trials.sh
tools/review.sh
tools/expansion.sh
tools/tray.sh
tools/audio.sh
tools/motion_check.sh
if [ -f .tools/env ];then
    source .tools/env >.tools/active.log 2>&1
    export ACTIONLINT_BIN="$PWD/.tools/actionlint"
fi
idf.py --version
cd firmware
./tools/validate.sh >../reports/validation.log 2>&1 || { tail -30 ../reports/validation.log; exit 1; }
h=$(sha256sum build/FoloToy-AI-Passport-full.bin | cut -d' ' -f1)
archive="build/firmware/$h"
python3 tools/archive_firmware.py verify "$archive"
install -m 644 "$archive/FoloToy-AI-Passport-full.bin" ../dist/Orbit-Motion-2.9.0-full-0x0.bin
install -m 644 "$archive/FoloToy-AI-Passport.bin" ../dist/Orbit-Motion-2.9.0-app-0x10000.bin
install -m 644 "$archive/manifest.json" ../dist/manifest.json
cd ..
(cd dist && sha256sum *.bin >SHA256SUMS && sha256sum -c SHA256SUMS)
tools/cpu.sh "firmware/$archive/FoloToy-AI-Passport.elf" | tee reports/cpu.log
