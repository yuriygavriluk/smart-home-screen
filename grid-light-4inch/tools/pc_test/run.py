"""Runs the program on this PC, without the board: all checks, and the screens as PNG.

  python tools\\pc_test\\run.py OUTDIR [services] [screens] [games]

Needs the packages pillow and ziglang (a C++ compiler), and one PlatformIO build done
before, for the libraries. It shows wrong logic, texts that do not fit and crashes. It
does not test the display, touch, real Wi-Fi, memory or speed: the board does."""
import os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
CORE = r"C:\pio\packages\framework-arduinoespressif32\cores\esp32"
if len(sys.argv) < 2:
    sys.exit(__doc__)
out, parts = sys.argv[1], sys.argv[2:] or ["services", "screens", "games"]
os.makedirs(out, exist_ok=True)
build = os.path.join(tempfile.gettempdir(), "smart-home-pc-test")
shutil.rmtree(build, ignore_errors=True)
shutil.copytree(os.path.join(PROJECT, "src"), build)
shutil.copytree(os.path.join(HERE, "board"), build, dirs_exist_ok=True)  # display.h is replaced
for f in ("WString.h", "WString.cpp"):
    shutil.copy(os.path.join(CORE, f), build)
shutil.copy(os.path.join(HERE, "test.cpp"), build)
exe = os.path.join(build, "test.exe")
done = subprocess.run([sys.executable, "-m", "ziglang", "c++", "-std=c++20", "-O1", "-w", "-DSCREEN_TEST", "-DARDUINOJSON_ENABLE_ARDUINO_STRING=1",
                       "-I", build, "-I", os.path.join(PROJECT, ".pio", "libdeps", "panel4", "ArduinoJson", "src"),
                       os.path.join(build, "test.cpp"), os.path.join(build, "WString.cpp"), "-o", exe], capture_output=True, text=True, encoding="utf-8")
if done.returncode:
    sys.exit("\n".join([l for l in done.stderr.splitlines() if "error" in l][:25]) or done.stderr[-3000:])


def run(part):
    r = subprocess.run([exe, part], capture_output=True, timeout=300, env=dict(os.environ, TZ="EET-2"))
    log, name, rows = [], None, []
    for line in r.stdout.decode("utf-8", "replace").splitlines():
        if line.startswith("SCREEN "):
            name, rows = line[7:], []
        elif line == "END" and name:
            picture = b"".join(bytes([(v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31]) * n for row in rows for n, v in row)
            Image.frombytes("RGB", (480, len(rows)), picture).save(os.path.join(out, name + ".png"))
            name = None
        elif name:
            rows.append([(int(n), int(c, 16)) for n, c in (p.split(":") for p in line.split())] if re.fullmatch(r"(\d+:[0-9a-f]+ ?)+", line) else [])
        else:
            log.append(line)
    if r.returncode or "FINISHED" not in log:
        log.append(f"CHECK FAILED {part} stopped with code {r.returncode}")
    return part, log


bad = 0
with ThreadPoolExecutor() as pool:
    for part, log in pool.map(run, parts):
        failed = [l for l in log if "FAILED" in l and "Update" not in l]
        bad += len(failed)
        open(os.path.join(out, part + ".log"), "w", encoding="utf-8").write("\n".join(log))
        print(f"{part}: {sum(l.startswith('CHECK ok') for l in log)} checks passed, {len(failed)} failed", *failed, sep="\n  ")
sys.exit(bool(bad))
