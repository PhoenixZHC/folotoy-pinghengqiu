"""Build the local review bundle and test the extracted files independently."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib
import os
import subprocess

root = Path(__file__).resolve().parents[1]
os.chdir(root)
name = "Orbit-Motion-2.9.0"
target = Path("dist", name + ".zip")

def run(*args, cwd=root):
    subprocess.run(args, check=True, cwd=cwd)

def check(base):
    run("./启动模拟器.sh", "--test", cwd=base)
    run("./启动模拟器.sh", "--test", "--standard", cwd=base)
    run("sha256sum", "--check", "SHA256SUMS", cwd=base / "dist")
    run("sha256sum", "--check", "SHA256SUMS", cwd=base / "dist/publish/2.9.0")
    run("sha256sum", "--check", "reports/generated.sha256", cwd=base)
    run("python3", "tools/check_assets.py", cwd=base)
    run("python3", "tests/artwork.py", cwd=base)
    assert not (base / "simulator/progress.sav").exists() or base == root
    assert (base / "firmware/main/orbit/device.c").is_file()

check(root)
paths = {Path(x) for x in [
    "README.md", "启动模拟器.sh", ".gitignore", ".clang-format",
    "simulator/main.c", "simulator/orbit", "dist/manifest.json", "dist/SHA256SUMS",
    "reports/Navigation.mp4", "reports/Tray.mp4", "reports/Tray.gif", "reports/tilt.png",
    "reports/Orbit.mp4", "reports/Tour.mp4", "reports/Levels.mp4", "reports/score.wav", "reports/cues.wav", "reports/observatory.wav", "reports/generated.sha256",
]}
for folder, patterns in [
    ("docs", ["*.md"]), ("tools", ["*.py", "*.sh", "default-en.patch"]), ("tests", ["*.h", "*.json", "*.py", "*.c", "*.sha256"]),
    ("licenses", ["*.txt"]), ("dist", [name + "-*.bin"]),
    ("dist/publish/2.9.0", [name + "-*-full-0x0.bin", "SHA256SUMS", "builds.json"]),
    ("reports/星轨玩法图", ["01-游戏封面.png", "02-倾斜控球.png", "03-避洞过关.png"]),
    ("reports", ["bank??.png", "*.log", "home_pair.png","more.png","*_en.png","languages.png","steel.png","battery.png","battery_pause.png","chapter.png","flawless.png","polish.png","logbook.png", "grades.png", "badges.png", "empty_days.png", "statistics.png", "platinum.png", "honors.png", "days.png", "perfect.png", "blue.png", "open_rail.png", "bridge.png", "relic.png", "relic_win.png", "lab.png", "custom.png", "rush.png", "rush_win.png", "combo.png", "expansion.png", "archive.png", "review.png", "fall.png", "turnover.png", "pause_lost.png", "pause_gem.png", "respawn.png", "skin_goal.png", "level??.png", "challenges.png", "workshop.png", "upgrade.png", "race_grid.png", "countdown.png", "warning.png", "mirror_win.png", "timed_end.png", "skin?.png", "sealed.png", "guide?.png", "date.png", "locked.png", "trials.png", "timed.png", "timeout.png", "mirror.png", "life.png", "gameover.png", "stars.png", "celebrate.png", "extras.png", "pickup.png", "triplet.png", "album.png", "master.png", "vortex.png", "landed.png", "silver.png", "fullhouse.png", "boards.png", "screens.png", "atlas.png", "fault.png",
                 "calibrate.png", "choose.png", "clear.png", "finale.png", "guide.png",
                 "standard.png", "checking.png", "sensor_bus.png", "sensor_stale.png", "home.png", "music.png", "effects.png", "muted.png", "options.png", "pause.png"]),
]:
    for pattern in patterns:
        paths.update(Path(folder).glob(pattern))
# Use the root index so the archive includes the complete firmware tree.
files = subprocess.check_output(["git", "ls-files", "-z", "--", "firmware/"])
paths.update(Path(os.fsdecode(f)) for f in files.split(b"\0") if f)
assert Path("firmware/main/orbit/art.bin") in paths, "Stage the firmware sources before packaging"
with TemporaryDirectory(dir=root / "dist") as temp:
    path = Path(temp) / target.name
    with ZipFile(path, "w", ZIP_DEFLATED, compresslevel=6) as archive:
        for p in sorted(paths):
            assert p.is_file() and not p.is_symlink() and not p.is_absolute(), p
            assert not set(p.parts) & {"build", ".tools", ".git", "managed_components", ".."}
            dest = name + "/" + p.as_posix()
            if p.suffix == ".log":
                data = p.read_text().replace(str(root), "$PROJECT").replace(str(Path.home()), "$HOME")
                archive.writestr(dest, data)
            else:
                archive.write(p, dest)
    run("unzip", "-tq", path)
    run("unzip", "-q", path, "-d", temp)
    extracted = Path(temp) / name
    check(extracted)
    run("./tools/reproduce.sh", cwd=extracted)
    os.replace(path, target)
digest = hashlib.sha256(target.read_bytes()).hexdigest()
target.with_suffix(".zip.sha256").write_text(digest + "  " + target.name + "\n")
print(f"PASS {len(paths)} files, {target.stat().st_size} bytes, SHA256 {digest}")
