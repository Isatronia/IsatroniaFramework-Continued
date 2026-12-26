"""Governance CLI. Run at the repository root."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

import documents


def git(*args, data=None):
    return subprocess.run(["git", *args], input=data, stdout=subprocess.PIPE, check=True).stdout


def names(*args):
    return set(git(args[0], "-z", *args[1:]).decode().split("\0")) - {""}


def content(path):
    return path.lower().endswith((".md", ".i18n.yaml"))


def working():
    files = {}
    for name in names("ls-files", "--cached", "--others", "--exclude-standard"):
        p = Path(name)
        if p.is_file():
            files[name] = p.read_bytes() if content(name) and not p.is_symlink() else b""
    return files


def index():
    """Read blobs by object ID, never substituting a working-tree copy."""
    files, reads = {}, {}
    for entry in git("ls-files", "--stage", "-z").split(b"\0"):
        if not entry:
            continue
        meta, raw = entry.split(b"\t", 1)
        mode, oid, stage = meta.split()
        name = raw.decode()
        if stage != b"0":
            raise ValueError("Unmerged file " + name)
        files[name] = b""
        if content(name):
            if not mode.startswith(b"100"):
                raise ValueError("Expected regular file " + name)
            reads[name] = oid
    data = git("cat-file", "--batch", data=b"".join(oid+b"\n" for oid in reads.values()))
    offset = 0
    for name, oid in reads.items():
        end = data.index(b"\n", offset)
        actual, kind, size = data[offset:end].split()
        if actual != oid or kind != b"blob":
            raise ValueError("Invalid index object " + name)
        offset = end + 1 + int(size)
        files[name] = data[end+1:offset]
        offset += 1
    return files


def validate(files, changed, links_only=False):
    errors = documents.links(files) if links_only else documents.check(files, changed)
    if errors:
        raise ValueError("\n".join(errors))
    return {"result": "PASS", "pages": sum(
        n.startswith("docs/") and n.endswith(".md") for n in files)}


def snapshot_path():
    return Path(git("rev-parse", "--git-path", "governance.json").decode().strip())


def related(name):
    return name.removesuffix(".i18n.yaml").removesuffix(".md").removesuffix(".zh")


def hashes(files, scope):
    return {n: hashlib.sha256(data.replace(b"\r\n", b"\n")).hexdigest()
            for n, data in files.items() if n.startswith("docs/") and content(n)
            and (not scope or related(n) in scope)}


def ancestor(old, new):
    return subprocess.run(["git", "merge-base", "--is-ancestor", old, new]).returncode == 0


def check_snapshot(goal_id, files=None):
    import tasks
    if not snapshot_path().is_file():
        raise ValueError("Run prepare before implementation")
    record = json.loads(snapshot_path().read_text("utf8"))
    if (record["goal"] != goal_id or record.get("branch") != tasks.branch()
            or record["base"] != tasks.dev() or not ancestor(record["head"], "HEAD")):
        raise ValueError("Goal, branch, dev or documentation history changed, repeat prepare")
    if record["hashes"] != hashes(working() if files is None else files, record["scope"]):
        raise ValueError("Documents changed, repeat prepare")
    return record


def run(args):
    if not Path(".git").exists():
        raise ValueError("Run from repository root")
    if args[:1] == ["task"]:
        import tasks
        return tasks.main(args[1:])
    if args[:1] == ["atomic"]:
        import atomic
        return atomic.run(args[1:])
    if args[:1] not in (["docs"], ["i18n"]):
        import gates
        return gates.run(args)
    parser = argparse.ArgumentParser()
    parser.add_argument("group", choices=["docs", "i18n"])
    parser.add_argument("action", choices=["check", "count", "links", "reachability", "write"])
    parser.add_argument("paths", nargs="*")
    parser.add_argument("--reviewed", action="store_true")
    parser.add_argument("--staged", action="store_true")
    opt = parser.parse_args(args)
    files = index() if opt.staged else working()
    if opt.action == "write":
        if opt.group != "i18n" or not opt.paths or not opt.reviewed or opt.staged:
            raise ValueError("Specify reviewed English paths and --reviewed, working tree only")
        updates = {}
        for name in opt.paths:
            path = Path(name).with_suffix(".i18n.yaml")
            if path.is_symlink() or not path.resolve().is_relative_to(Path("docs").absolute()):
                raise ValueError("Unsafe destination")
            updates[path] = documents.seal(files, name)
        for path, body in updates.items():
            path.write_text(body, encoding="utf8", newline="\n")
        return {"updated": [p.as_posix() for p in updates]}
    if opt.paths or opt.reviewed:
        raise ValueError("Paths and --reviewed require i18n write")
    if opt.action == "count":
        return {n: documents.count(files[n].decode("utf8")) for n in sorted(files)
                if n.lower().endswith(".md")}
    return validate(files, set(files), opt.action in ("links", "reachability"))


def main(argv):
    structured = argv[:1] == ["--json"]
    try:
        result = run(argv[int(structured):])
    except (ValueError, OSError, subprocess.CalledProcessError, KeyError) as exc:
        print(json.dumps({"error": str(exc)}) if structured else str(exc), file=sys.stderr)
        return 1
    print(json.dumps(result, indent=None if structured else 2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
