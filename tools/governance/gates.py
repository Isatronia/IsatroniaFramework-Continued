"""Local preparation, index checks and Git lifecycle integration."""
import argparse
import json
from pathlib import Path
import re
import subprocess

import gov
import tasks


def prepare(args):
    if (args.level == "L0") != (args.goal is None):
        raise ValueError("Use --goal for L1 and L2 only")
    if args.level != "L0":
        tasks.ident(args.goal)
        goal = tasks.main(["status", args.goal])["goal"]
        if goal["level"] != args.level or goal["state"] != "DOCUMENTED":
            raise ValueError("Expected DOCUMENTED goal with matching review level")
    files = gov.working()
    gov.validate(files, set())
    for name in args.docs:
        if name not in files or not name.startswith("docs/") or name != gov.related(name)+".md":
            raise ValueError("Expected English page: " + name)
    scope = [gov.related(n) for n in args.docs]
    reason = args.reason.strip()
    if "\n" in reason or "\r" in reason:
        raise ValueError("Use a one-line exemption")
    changes = gov.names("diff", "--name-only", "HEAD", "--", "docs/")
    changes |= gov.names("ls-files", "--others", "--exclude-standard", "--", "docs/")
    check_scope(changes, scope, reason)
    record = dict(head=tasks.head(), level=args.level, goal=args.goal, reason=reason,
                  scope=scope, hashes=gov.hashes(files, scope))
    target = gov.snapshot_path()
    tmp = target.with_suffix(".tmp")
    tmp.write_text(json.dumps(record), "utf8")
    tmp.replace(target)
    return {"prepared": args.level, "base": record["head"], "goal": args.goal}


def check_scope(changes, scope, reason):
    pages = [p for p in changes if p.startswith("docs/") and p.endswith(".md")]
    if not pages and not reason:
        raise ValueError("No formal page change. Record --reason")
    if scope and any(gov.related(p) not in scope for p in pages):
        raise ValueError("Include every edited pair or prepare without --docs")


def load():
    if not gov.snapshot_path().exists():
        raise ValueError("Missing preparation, run prepare")
    record = json.loads(gov.snapshot_path().read_text("utf8"))
    if record["level"] in ("L1", "L2"):
        tasks.ident(record["goal"])
    elif record["level"] != "L0" or record["goal"] is not None:
        raise ValueError("Unexpected review level or goal")
    return record


def verify():
    files = gov.index()
    changed = gov.names("diff", "--cached", "--no-renames", "--name-only", "HEAD")
    if not changed:
        raise ValueError("No staged changes")
    for name in changed.intersection(files):
        if name.lower().endswith((".png", ".vsdx")):
            raise ValueError("Keep binary artwork local: " + name)
        if name.startswith(".agents/work/"):
            raise ValueError("Temporary records cannot be committed")
    goal = load()["goal"]
    record = gov.check_snapshot(goal, files)
    gov.check_snapshot(goal)
    check_scope(changed, record["scope"], record["reason"])
    gov.validate(files, changed)
    if goal:
        tasks.check_ready(goal, record["level"])
    return {"verified": record["level"], "goal": goal}


def message(text):
    lines = [line for line in text.splitlines() if not line.startswith("#")]
    if not lines or len(lines[0]) >= 72 or not re.fullmatch(
            r"[a-z]+(?:\([^)]+\))?!?: \S.*", lines[0]):
        raise ValueError("Expected conventional subject under 72 characters")
    if not any(re.match(r"Verification:\s*\S", line) for line in lines[1:]):
        raise ValueError("Include Verification: <actual results>")
    reason = load()["reason"]
    if reason and "Docs-Impact: " + reason not in lines[1:]:
        raise ValueError("Include Docs-Impact: " + reason)
    return {"message": "PASS"}


def install():
    existing = subprocess.run(["git", "config", "--get", "core.hooksPath"],
                              stdout=subprocess.PIPE, check=False)
    if existing.returncode not in (0, 1) or existing.stdout.strip() not in (b"", b".githooks"):
        raise ValueError("Existing hooks path, reconcile it manually first")
    for name in ("pre-commit", "commit-msg", "post-commit", "pre-merge-commit"):
        if not (Path(".githooks") / name).is_file():
            raise ValueError("Missing hook: " + name)
    for branch in ("dev", "master"):
        key = f"branch.{branch}.mergeOptions"
        value = subprocess.run(["git", "config", "--get", key], capture_output=True)
        if value.returncode == 1:
            gov.git("config", "--local", key, "--no-ff")
        elif value.stdout.strip() != b"--no-ff":
            raise ValueError("Reconcile existing " + key)
    gov.git("config", "--local", "core.hooksPath", ".githooks")
    return {"hooks": ".githooks"}


def run(argv):
    parser = argparse.ArgumentParser(prog="gov")
    sub = parser.add_subparsers(dest="cmd", required=True)
    prep = sub.add_parser("prepare")
    prep.add_argument("--level", required=True, choices=["L0", "L1", "L2"])
    prep.add_argument("--goal")
    prep.add_argument("--reason", default="")
    prep.add_argument("--docs", nargs="+", default=[])
    sub.add_parser("verify")
    sub.add_parser("install-hooks")
    sub.add_parser("commit-msg").add_argument("path", type=Path)
    sub.add_parser("post-commit")
    args = parser.parse_args(argv)
    if args.cmd == "prepare":
        return prepare(args)
    if args.cmd == "verify":
        return verify()
    if args.cmd == "install-hooks":
        return install()
    if args.cmd == "commit-msg":
        return message(args.path.read_text("utf8"))
    record = load()
    if gov.git("rev-parse", "HEAD^").decode().strip() != record["head"]:
        raise ValueError("Unexpected parent, inspect the committed change before recovery")
    if record["goal"]:
        tasks.finish(record["goal"])
    gov.snapshot_path().unlink()
    return {"committed": tasks.head()}
