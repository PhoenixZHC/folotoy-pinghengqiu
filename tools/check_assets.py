"""Cross-check delivery files, test evidence and the exact embedded program."""
from pathlib import Path
import hashlib
import json
import re

root = Path(__file__).resolve().parents[1]
dist = root / "dist"
manifest = json.loads((dist / "manifest.json").read_text())
descriptor = manifest["app_descriptor"]
assert descriptor["version"] == "2.9.0" and descriptor["idf_version"] == "v5.5.3"
assert manifest["target"] == "esp32c3" and manifest["flash_size_bytes"] == 0x800000
assert manifest["image_offsets"]["FoloToy-AI-Passport.bin"] == 0x10000
prefix = "Orbit-Motion-" + descriptor["version"]
app = (dist / (prefix + "-app-0x10000.bin")).read_bytes()
full = (dist / (prefix + "-full-0x0.bin")).read_bytes()
assert full[0x10000:] == app
assert len(app) <= 0x7f0000 and len(full) <= 0x800000
for binary, kind in [(app, ""), (full, "-full")]:
    entry = manifest["files"]["FoloToy-AI-Passport" + kind + ".bin"]
    assert len(binary) == entry["size"]
    assert hashlib.sha256(binary).hexdigest() == entry["sha256"]
assert manifest["full_bin_sha256"] == hashlib.sha256(full).hexdigest()
art_dir = root / "firmware/main/orbit"
art = (art_dir / "art.bin").read_bytes()
assert app.count(art) == 1
assert len(art) == int(re.search(r"art_bytes=(\d+)", (art_dir / "art.h").read_text())[1])
elf = manifest["app_elf_sha256"]
assert descriptor["embedded_elf_sha256"] == manifest["files"]["FoloToy-AI-Passport.elf"]["sha256"] == elf
# ESP-IDF stores the ELF hash at offset 144 in the first segment's app descriptor.
assert app[32:36] == bytes.fromhex("3254cdab")
assert app[32 + 144:32 + 176].hex() == elf
assert app[48:80].split(b"\0")[0].decode() == descriptor["version"]

variants = dist / "publish" / descriptor["version"]
builds = json.loads((variants / "builds.json").read_text())
for lang in ("zh-CN", "en"):
    info = builds[lang]
    image = (variants / f"{prefix}-{lang}-full-0x0.bin").read_bytes()
    assert info["filename"] == f"{prefix}-{lang}-full-0x0.bin"
    assert info["offset"] == "0x0" and len(image) == info["bytes"]
    assert hashlib.sha256(image).hexdigest() == info["sha256"]
    assert image[0x10000 + 176:0x10000 + 208].hex() == info["elf_sha256"]
    # A local rebuild may have a different timestamp and ELF from the published pair.
    if manifest["full_bin_sha256"] == builds["zh-CN"]["sha256"]:
        assert (image == full) == (lang == "zh-CN")
    report = (root / "reports" / f"default-{lang}.log").read_text()
    assert report.startswith("ELF SHA256 " + info["elf_sha256"])
    assert "PASS 32/32 boards, no falls, language retained" in report
print("PASS Chinese and English default images, ELF identities and RV32 records")

def log(name):
    return (root / "reports" / (name + ".log")).read_text()

import wave
for name,frames in [("score",3425280),("cues",240000),("observatory",384000)]:
    with wave.open(str(root/"reports"/(name+".wav")),"rb") as wav:
        assert wav.getparams()[:4]==(1,2,16000,frames)
logs = log("cpu")
assert logs.startswith("ELF SHA256 " + elf)
assert logs.count("clear in ") == 32
assert logs.count("rendered") == 133 and "PASS RV32 trial" in logs
assert "PASS RV32 bilingual home and language reload" in logs
assert "PASS RV32 switch bonus" in logs and "PASS RV32 logbook" in logs
assert "PASS RV32 fine tilt" in logs and "PASS RV32 face down" in logs
assert 'PASS RV32 audio matches 9600' in logs
assert "PASS RV32 Motion-only startup, no retry on Standard" in logs
assert "PASS RV32 tray projection" in logs
assert "96/96 crystals, portal recovery" in logs
for sample in ("reaction", "holdout"):
    assert log(sample).strip().endswith(
        "Clean clears per 1536: 1536 / 1536 / 1536; pits 0, portals 0, 60s cutoffs 0"
    ), sample
for name, checks in {
    "motion_check": ["PASS sampling worker stopped after one absent-chip check without retry", "PASS recoverable bus error", "PASS Motion-only screen"],
    "audio": ["PASS five scores", "PASS 11 levels", "PASS legacy modes", "PASS score 4 loop", "PASS 24s sound settings reel"],
    "tray": ["PASS 225 views", "PASS four directions", "PASS 8s gravity sweep"],
    "storage": ["PASS language changes survive NVS", "PASS bounded automatic retries", "PASS device storage code","PASS mute and independent volume"],
    "expansion": ["PASS 4096 expedition shuffles", "PASS 2048 custom combinations"],
    "review": ["PASS low battery enter/exit", "PASS 51200 variable-cadence"],
    "trials": ["PASS booster edge", "PASS daily clear", "PASS 36525 daily dates"],
    "explore": ["96/96", "72/72 exits to goal"],
    "manual": ["32/32 PASS"],
    "keyboard": ["32/32 PASS"],
    "sdl": ["PASS SDL language toggle", "PASS SDL Standard", "PASS SDL paused sound controls", "PASS desktop save retry", "audio queue PASS"],
    "artwork": ["PASS 505 opaque sprites", (root / "tests/artwork.sha256").read_text().strip()],
}.items():
    report = log(name)
    assert all(check in report for check in checks), name
print("PASS release images, 0x10000 segment, embedded artwork, ELF identity and 133 CPU frame comparisons")
print("PASS 2.9.0 regression reports for gameplay, controls, rendering and save recovery")
