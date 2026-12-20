#!/bin/bash
# Rebuild the boards, test paths and original artwork away from the working tree.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir -p "$tmp"/{firmware/main/orbit,tests,tools,reports}
cp tools/*.py "$tmp/tools/"
cp reports/generated.sha256 "$tmp/reports/"
cp tests/artwork.py "$tmp/tests/"
(
    cd "$tmp"
    python3 --version
    python3 -c 'import PIL; print("Pillow", PIL.__version__)'
    python3 tools/levels.py >levels.log
    tail -1 levels.log
    python3 tools/art.py
    sha256sum --check reports/generated.sha256
    python3 tests/artwork.py
)
echo "PASS clean regeneration of boards, paths, artwork and pixel digest"
