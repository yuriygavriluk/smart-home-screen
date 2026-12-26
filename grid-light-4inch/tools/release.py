"""Builds, signs and publishes a new version on GitHub, for updates over Wi-Fi.

  C:\\pio\\penv\\Scripts\\python.exe tools\\release.py 1.1.0 "What is new" [--dry-run]

Run from PowerShell on the main branch with everything committed. It stops if a private value
is found in the program or in git. --dry-run does everything except committing and publishing.
The signing key is in %USERPROFILE%\\.smart-home-screen\\update-key.pem. Keep a copy of it:
without it the board accepts no more updates, and needs the USB cable once."""
import base64, hashlib, json, os, re, shutil, subprocess, sys
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from private_values import PROJECT, REPO, git, search, search_history

KEY = os.path.join(os.path.expanduser("~"), ".smart-home-screen", "update-key.pem")
PRODUCT = "smart-home-4848s040"
VERSION_H = os.path.join(PROJECT, "src", "version.h")
FIRMWARE = os.path.join(PROJECT, ".pio", "build", "panel4", "firmware.bin")


def make_manifest(firmware, version, notes, product=PRODUCT):
    """The signed update.json for a program file."""
    key = serialization.load_pem_private_key(open(KEY, "rb").read(), None)
    public = key.public_key().public_bytes(serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo)
    if public.decode().split("\n")[1] not in open(os.path.join(PROJECT, "src", "self_update.h"), encoding="utf-8").read():
        sys.exit("The signing key does not belong to the public key in src/self_update.h")
    manifest = json.dumps({"product": product, "version": version, "size": len(firmware),
                           "sha256": hashlib.sha256(firmware).hexdigest(), "notes": notes})
    signature = key.sign(manifest.encode(), ec.ECDSA(hashes.SHA256()))
    return json.dumps({"manifest": manifest, "signature": base64.b64encode(signature).decode()})


def run(*args, **kw):
    if subprocess.run(args, cwd=REPO, **kw).returncode:
        sys.exit("Stopped: " + " ".join(args[:3]) + " failed")


def main():
    args = [a for a in sys.argv[1:] if a != "--dry-run"]
    dry = "--dry-run" in sys.argv
    if len(args) != 2 or not re.fullmatch(r"\d+\.\d+\.\d+", args[0]) or not args[1].isascii():
        sys.exit(__doc__ + "\n\nThe screen's font has no other letters than English ones.")
    version, notes = args
    number = lambda v: [int(n) for n in v.split(".")]
    text = open(VERSION_H, encoding="utf-8", newline="").read()
    old = re.search(r'APP_VERSION "([\d.]+)"', text)[1]
    published = git("tag", "--list", "v*").decode().split()
    if "v" + version in published or number(version) < number(old) or (published and version == old):
        sys.exit(f"Version {version} is not newer than {old}")
    if not dry and (git("status", "--porcelain").strip() or git("branch", "--show-current").strip() != b"main"):
        sys.exit("Commit everything and switch to main first")
    if not dry and not shutil.which("gh"):
        sys.exit("The GitHub tool gh is not installed")

    open(VERSION_H, "w", encoding="utf-8", newline="").write(text.replace(f'"{old}"', f'"{version}"'))
    try:
        env = dict(os.environ, PLATFORMIO_BUILD_CACHE_DIR=r"C:\pio\buildcache", PYTHONIOENCODING="utf-8")
        run(r"C:\pio\penv\Scripts\pio.exe", "run", "-s", "-d", PROJECT, "-e", "panel4", env=env)
        firmware = open(FIRMWARE, "rb").read()
        if version.encode() not in firmware:
            sys.exit("The built program does not contain the new version number")
        bad = search(firmware) + search_history()
        if bad:
            sys.exit("PRIVATE VALUES FOUND, nothing published: " + ", ".join(bad))
    except BaseException:
        open(VERSION_H, "w", encoding="utf-8", newline="").write(text)
        raise
    out = os.path.join(PROJECT, ".pio", "release")
    os.makedirs(out, exist_ok=True)
    shutil.copy(FIRMWARE, os.path.join(out, "firmware.bin"))
    open(os.path.join(out, "update.json"), "w", newline="\n").write(make_manifest(firmware, version, notes))
    print(f"Version {version}: {len(firmware)} bytes, signed, no private values")
    if dry:
        open(VERSION_H, "w", encoding="utf-8", newline="").write(text)
        return
    if version != old:
        run("git", "commit", "-q", "-m", f"Version {version}", "--", VERSION_H)
    run("git", "tag", "v" + version)
    run("git", "push", "origin", "main", "v" + version)
    # Both files are uploaded before the release becomes visible as the latest one.
    run("gh", "release", "create", "v" + version, os.path.join(out, "firmware.bin"),
        os.path.join(out, "update.json"), "--title", version, "--notes", notes, "--verify-tag")


if __name__ == "__main__":
    main()
