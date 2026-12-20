#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tests/clearance.py | tee reports/clearance.log
tools/check.sh
tools/stress.sh
tools/trials.sh
tools/review.sh
tools/expansion.sh
tools/tray.sh
tools/audio.sh
tools/motion_check.sh
tools/simulator.sh | tee reports/sdl.log
(cd dist && sha256sum --check SHA256SUMS)
hash=$(sha256sum dist/*full-0x0.bin | cut -d' ' -f1)
bundle="firmware/build/firmware/$hash"
python3 firmware/tools/archive_firmware.py verify "$bundle"
tools/cpu.sh "$bundle/FoloToy-AI-Passport.elf" | tee reports/cpu.log
tools/navigation.sh | tee reports/navigation.log
tools/record.sh | tee reports/video.log
tools/tour.sh
python3 tools/check_assets.py
