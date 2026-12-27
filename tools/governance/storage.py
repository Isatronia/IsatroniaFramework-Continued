"""Local release-cycle state shared by all worktrees. Mutations require lock()."""
from contextlib import contextmanager
import os
import hashlib
from pathlib import Path
import re
import subprocess
import tempfile
import threading

import yaml

NUMBER = r"(?:0[1-9]|[1-9][0-9]+)"
GOAL = re.compile(rf"G({NUMBER})([A-Z]?)")
_local = threading.local()


def goal_id(value):
    if not GOAL.fullmatch(value):
        raise ValueError(f"Invalid goal ID: {value}")
    return value


def local_id(value, prefix):
    if prefix not in ("T", "Q", "AC") or not re.fullmatch(prefix + NUMBER, value):
        raise ValueError(f"Invalid {prefix} ID: {value}")
    return value


def task_id(value):
    return local_id(value, "T")


def _git(*args):
    return subprocess.check_output(["git", *args]).decode().rstrip("\n")


def worktree():
    return Path.cwd().resolve().as_posix()


def _safe(path):
    if path.is_symlink() or path.is_junction():
        raise ValueError(f"Linked governance path: {path}")
    return path


def _directory():
    if hasattr(_local, "directory"):
        return _local.directory
    common = _git("rev-parse", "--path-format=absolute", "--git-common-dir")
    return _safe(Path(common) / "governance")


def root():
    return _safe(_directory() / "work")


def _write(path, raw):
    _safe(path)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        tmp = Path(stream.name)
        stream.write(raw)
    try:
        tmp.replace(path)
    finally:
        tmp.unlink(missing_ok=True)


def save_cycle(data):
    _write(_directory() / "cycle.yaml", yaml.safe_dump(data).encode())


def register(key):
    data = cycle()
    data["records"].append(key)
    save_cycle(data)


def retire(key):
    data = cycle()
    if key in data["records"]:
        data["records"].remove(key)
        save_cycle(data)


def cycle():
    path = _safe(_directory() / "cycle.yaml")
    data = yaml.safe_load(path.read_bytes())
    if (not isinstance(data, dict) or data.get("schema") != 1
            or type(data.get("last")) is not int or data["last"] < 0
            or not isinstance(data.get("suffix"), dict)):
        raise ValueError("Invalid cycle, recover cycle.yaml before continuing")
    if any(not re.fullmatch("G" + NUMBER, str(k)) or not re.fullmatch("[A-Z]", str(v))
           for k, v in data["suffix"].items()):
        raise ValueError("Invalid correction counters")
    if "records" not in data:
        data["records"] = sorted(folder.name for folder in root().iterdir())
    return data


def _advance(data, key):
    match = GOAL.fullmatch(key)
    if match:
        number, suffix = match.groups()
        data["last"] = max(data["last"], int(number))
        if suffix:
            main = "G" + number
            data["suffix"][main] = max(data["suffix"].get(main, ""), suffix)


def _legacy():
    # Inspect all linked checkouts before copying. Never follow links or overwrite a conflict.
    sources = {}
    for entry in _git("worktree", "list", "--porcelain", "-z").split("\0"):
        if not entry.startswith("worktree "):
            continue
        checkout = Path(entry[9:])
        old = _safe(_safe(checkout / ".agents") / "work")
        if not old.exists():
            continue
        for folder in old.iterdir():
            if not _safe(folder).is_dir():
                continue
            key = folder.name
            if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_-]{0,63}", key) or key in sources:
                raise ValueError(f"Resolve conflicting legacy goal {folder}")
            path = _safe(folder / "current.md")
            start, header, body = path.read_text(encoding="utf8").split("---\n", 2)
            record = yaml.safe_load(header)
            if start or record["id"] != key:
                raise ValueError(f"Invalid legacy goal {folder}")
            record["worktree"] = checkout.resolve().as_posix()
            header = yaml.safe_dump(record, allow_unicode=True, sort_keys=False)
            sources[key] = {"current.md": f"---\n{header}---\n{body}".encode()}
            for child in _safe(folder / "tasks").glob("*.md"):
                sources[key]["tasks/" + child.name] = _safe(child).read_bytes()
    return sources


def _initialize():
    data = dict(schema=1, tag=None, last=0, suffix={})
    # Recover already integrated numbers even if old task clean removed the records.
    refs = _git("for-each-ref", "--format=%(refname)", "refs/heads").splitlines()
    if "refs/heads/dev" in refs:
        scope = "refs/heads/dev"
        if "refs/heads/master" in refs:
            tags = _git("tag", "--points-at", "refs/heads/master").splitlines()
            for tag in tags:
                if re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+", tag):
                    data["tag"] = tag
                    scope = "refs/heads/master.." + scope
                    break
        for line in _git("log", "--first-parent", "--format=%B", scope).splitlines():
            if line.startswith(("Goal: ", "Correction: ")):
                _advance(data, line.split(": ", 1)[1])
    sources = _legacy()
    for folder in root().iterdir():
        if folder.name not in sources:
            raise ValueError("Missing cycle.yaml with existing records, restore it first")
    for key, files in sources.items():
        _advance(data, key)
        folder = _safe(root() / key)
        for name, raw in files.items():
            path = folder / name
            _safe(path.parent).mkdir(parents=True, exist_ok=True)
            if _safe(path).exists() and path.read_bytes() != raw:
                raise ValueError(f"Conflicting migration: {path}")
            _write(path, raw)
    data["records"] = sorted(sources)
    save_cycle(data)


@contextmanager
def lock(allow_release=False):
    if hasattr(_local, "directory"):
        yield
        return
    directory = _directory()
    directory.mkdir(exist_ok=True)
    with _safe(directory / ".lock").open("a+b") as stream:
        if os.name == "nt":
            import msvcrt
            stream.seek(0)
            msvcrt.locking(stream.fileno(), msvcrt.LK_LOCK, 1)
        else:
            import fcntl
            fcntl.flock(stream, fcntl.LOCK_EX)
        _local.directory = directory
        try:
            root().mkdir(exist_ok=True)
            if not _safe(directory / "cycle.yaml").exists():
                _initialize()
            if not allow_release and cycle().get("release"):
                raise ValueError("Resume interrupted release first")
            yield
        finally:
            del _local.directory


def allocate(key):
    data = cycle()
    if key == "AUTO" or re.fullmatch("G" + NUMBER, key):
        expected = f"G{data['last'] + 1:02d}"
        selector = "AUTO"
    else:
        main = key[:-1]
        if not re.fullmatch("G" + NUMBER, main) or not _safe(root() / main).is_dir():
            raise ValueError(f"Unknown correction parent: {main}")
        previous = data["suffix"].get(main, "@")
        if previous == "Z":
            raise ValueError("Correction suffixes exhausted, replan")
        expected = main + chr(ord(previous) + 1)
        selector = main + "+"
    if key not in (selector, expected) or (root() / expected).exists():
        raise ValueError(f"Expected next available goal {expected}")
    _advance(data, expected)
    save_cycle(data)
    return expected


def inventory():
    files = {}
    for path in root().rglob("*"):
        if _safe(path).is_file():
            files[path.relative_to(root()).as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
    return files


def reset(tag):
    """After the release transaction only. The journal survives interrupted cleanup."""
    data = cycle()
    if data.get("release", {}).get("tag") != tag:
        raise ValueError("Missing release journal")
    saved = data["release"]["files"]
    if any(saved.get(name) != digest for name, digest in inventory().items()):
        raise ValueError("Records changed during release, inspect before recovery")
    for folder in root().iterdir():
        _safe(folder)
        children = _safe(folder / "tasks")
        for child in children.glob("*.md"):
            task_id(child.stem)
            _safe(child).unlink()
        if children.exists():
            children.rmdir()
        _safe(folder / "current.md").unlink(missing_ok=True)
        folder.rmdir()
    save_cycle(dict(schema=1, tag=tag, last=0, suffix={}, records=[]))
