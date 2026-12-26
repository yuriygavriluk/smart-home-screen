"""Private values of this project, and a search for them. Never prints a value.
As a program: checks everything git has (all branches, all history), or, with file
names, those files. Ends with an error if a private value is found.

  C:\\pio\\penv\\Scripts\\python.exe tools\\private_values.py [FILE ...]"""
import hashlib, json, os, subprocess, sys
TOOLS = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(TOOLS)
REPO = os.path.dirname(PROJECT)
LOGINS = os.path.join(PROJECT, "device_logins.json")
md5 = lambda t: hashlib.md5(t.encode()).hexdigest() if t else ""


def load(path):
    try:
        return json.load(open(path, encoding="utf-8"))
    except FileNotFoundError:
        return {}


def device_logins():
    """What the board needs: device_logins.json plus the Salus login as MD5 hashes."""
    logins = dict(load(LOGINS).get("device", {}))
    if not logins:
        sys.exit("device_logins.json is missing or empty")
    salus = load(os.path.join(REPO, "salus_config.json"))
    password = salus.get("password") or ""
    plain = "".join(c for c in password if c.isascii() and c.isalnum())  # how old accounts stored it
    logins["salus_email"] = (salus.get("email") or "").strip()
    logins["salus_md5"] = md5(password)
    logins["salus_md5_old"] = md5(plain) if plain != password else ""
    return logins


def private_values():
    found = {}

    def walk(name, value):
        if isinstance(value, dict):
            for k, v in value.items():
                walk(f"{name}.{k}", v)
        elif isinstance(value, list):
            for i, v in enumerate(value):
                walk(f"{name}[{i}]", v)
        elif isinstance(value, (str, int)) and len(str(value)) >= 5 and "url" not in name:
            found[str(value).encode()] = name  # shorter ones would match by chance

    walk("board", device_logins())
    walk("private", load(LOGINS).get("also_private", []))
    for f in ("config.json", "salus_config.json", "deye_local.json"):
        walk(f, load(os.path.join(REPO, f)))
    return found


def search(data):
    low = data.lower()
    return sorted({name for value, name in private_values().items() if value.lower() in low})


def git(*args):
    return subprocess.run(["git", "-C", REPO, *args], capture_output=True, check=True).stdout


def search_history(revs=("--all",)):
    """File contents (text and binary), messages, authors and file names of all commits."""
    names = search(git("log", "--format=%an %ae %cn %ce%n%B", "--name-only", *revs))
    ids = b"\n".join({l.split()[0] for l in git("rev-list", "--objects", *revs).splitlines()})
    blobs = subprocess.run(["git", "-C", REPO, "cat-file", "--batch"], input=ids, capture_output=True, check=True).stdout
    return sorted(set(names) | set(search(blobs)))


if __name__ == "__main__":
    if sys.argv[1:]:
        bad = {f: search(open(f, "rb").read()) for f in sys.argv[1:]}
    else:
        bad = {"git history": search_history()}
    for where, names in bad.items():
        print(f"{where}: " + ("PRIVATE VALUES FOUND: " + ", ".join(names) if names else "clean"))
    sys.exit(any(bad.values()))
