"""Local, recoverable coordination records. All paths are relative to the repo root."""
import argparse
import hashlib
import os
import re
import subprocess
import tempfile
from contextlib import contextmanager
from pathlib import Path, PureWindowsPath

import yaml

import documents

WORK = Path(".agents/work")
GOAL = {
    "PROPOSED": {"APPROVED"},
    "APPROVED": {"DOCUMENTED"},
    "DOCUMENTED": {"IMPLEMENTING"},
    "IMPLEMENTING": {"DOCUMENTED", "REVIEWING"},
    "REVIEWING": {"IMPLEMENTING", "DOCUMENTED", "VERIFYING"},
    "VERIFYING": {"IMPLEMENTING", "DOCUMENTED", "READY"},
    "READY": {"IMPLEMENTING", "DOCUMENTED", "REVIEWING"},
}
CHILD = {
    "PENDING": set(),
    "ASSIGNED": {"IN_PROGRESS"},
    "IN_PROGRESS": {"IN_REVIEW"},
    "IN_REVIEW": {"IN_PROGRESS", "VERIFIED"},
    "VERIFIED": {"INVALIDATED"},
    "INVALIDATED": {"IN_PROGRESS"},
}


reserved = getattr(os.path, "isreserved", lambda name: ":" in name)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def git(*args):
    return subprocess.run(["git", *args], check=True, stdout=subprocess.PIPE).stdout


def head():
    return git("rev-parse", "HEAD").decode().strip()


def dev():
    return git("rev-parse", "--verify", "refs/heads/dev").decode().strip()


def branch():
    return git("branch", "--show-current").decode().strip()


def baseline():
    source = branch()
    require(source and source not in ("dev", "master"), "Use a feature branch")
    base = dev()
    require(git("merge-base", base, "HEAD").decode().strip() == base,
            "Merge dev into the feature branch first")
    return source, base


def confirm_base(goal):
    require(baseline() == (goal["branch"], goal["base"]),
            "Wrong branch or dev moved, reconcile the goal first")


def dirty():
    return bool(git("diff", "--cached", "--name-only", "HEAD")
                or git("diff", "--name-only"))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def safe(path):
    for part in [*reversed(path.parents), path]:
        require(not (part.is_symlink() or part.is_junction()), f"Linked path: {part}")
    return path


def ident(value):
    require(value and re.fullmatch(r"[A-Za-z][A-Za-z0-9_-]{0,63}", value)
            and not reserved(value), f"Invalid ID: {value}")
    return value


def paths(names):
    for name in names:
        require(name and "\\" not in name and not PureWindowsPath(name).drive
                and not any(part in ("", ".", "..") or reserved(part)
                            for part in name.split("/"))
                and name.split("/")[0].casefold() != ".git"
                and not (name.casefold() + "/").startswith(".agents/work/"),
                f"Invalid file path: {name}")
        require(not safe(Path(name)).is_dir(), f"Claim files, not directories: {name}")
    return names


@contextmanager
def locked():
    safe(WORK).mkdir(parents=True, exist_ok=True)
    with safe(WORK / ".lock").open("a+b") as stream:
        if os.name == "nt":
            import msvcrt
            stream.seek(0)
            msvcrt.locking(stream.fileno(), msvcrt.LK_LOCK, 1)
        else:
            import fcntl
            fcntl.flock(stream, fcntl.LOCK_EX)
        yield  # Closing the descriptor releases the OS lock, even after a crash.


def check_length(path, raw):
    size = documents.count(raw)
    require(size <= documents.LIMIT,
            f"{path}: {size} units exceeds {documents.LIMIT}, split the record")


def identity(name):
    require(isinstance(name, str) and name.strip(), "Nonblank identity required")
    return name.strip().casefold()


def read(path):
    raw = safe(path).read_text(encoding="utf-8")
    check_length(path, raw)
    start, header, body = raw.split("---\n", 2)
    data = yaml.safe_load(header)
    require(not start and isinstance(data, dict) and data.get("schema") == 1
            and data.get("id") == (path.parent.name if path.name == "current.md"
                                   and path.parent.parent == WORK else path.stem),
            f"Invalid record: {path}")
    paths(data["writes"])
    return data, body


def save(path, record, body, reason=""):
    record["revision"] += 1
    event = f'{record["revision"]} {record["state"]}'
    record["history"].append(f"{event} {reason}".rstrip())
    if record["state"] in ("VERIFIED", "READY"):
        record.setdefault("results", []).append({
            "revision": record["revision"], "reviewer": record["reviewer"],
            "evidence": record["evidence"], "at": head(),
        })
    raw = "---\n" + yaml.safe_dump(record, allow_unicode=True, sort_keys=False) + "---\n" + body
    check_length(path, raw)
    safe(path).parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        tmp = Path(stream.name)
        stream.write(raw.encode("utf-8"))
    try:
        tmp.replace(path)
    finally:
        tmp.unlink(missing_ok=True)
    return record


def children(folder):
    return {ident(p.stem): read(p)[0] for p in safe(folder / "tasks").glob("*.md")}


def owners(extra=None):
    claims = {}
    for path in WORK.glob("*/current.md"):
        folder = path.parent
        goal = read(path)[0]
        if goal["state"] in ("DONE", "CANCELLED"):
            continue
        for item in [goal, *children(folder).values()]:
            if item["state"] != "CANCELLED":
                claims[(folder.name, item["id"])] = item["writes"]
    if extra:
        claims[extra[:2]] = extra[2]
    used = {}
    for key, files in claims.items():
        for name in files:
            norm = name.casefold()
            require(norm not in used, f"Duplicate claim: {name} by {key} and {used.get(norm)}")
            used[norm] = key
    return used


def fingerprint(record):
    return {name: digest(Path(name).read_bytes()) if Path(name).exists() else None
            for name in record["writes"]}


def stale(items):
    bad = {key for key, t in items.items()
           if t["state"] != "VERIFIED" or t["files"] != fingerprint(t)}
    while more := {k for k, t in items.items() if k not in bad and bad.intersection(t["depends"])}:
        bad.update(more)
    return sorted(k for k in bad if items[k]["state"] == "VERIFIED")


def current_tree(goal, items):
    confirm_base(goal)
    tip = head()
    require(not dirty(), "Commit tracked changes before review")
    require(not stale(items), "Stale child evidence")
    require(not items or any(t["state"] == "VERIFIED" for t in items.values()),
            "No verified child")
    require(goal["level"] != "L2" or items, "L2 requires child tasks")
    require(all(t["state"] in ("VERIFIED", "CANCELLED") for t in items.values()), "Incomplete child")
    claims = owners()
    changed = git("diff", "--no-renames", "--name-only", "-z", goal["base"], tip, "--")
    require(changed, "No committed changes to integrate")
    for name in changed.decode().rstrip("\0").split("\0"):
        g, task = claims.get(name.casefold(), (None, None))
        require(g == goal["id"] and (task == g or items[task]["state"] == "VERIFIED"),
                f"No verified assignment for {name}")
    for t in [goal, *items.values()]:
        if t["state"] == "VERIFIED" or t is goal:
            for name in t["writes"]:
                if Path(name).exists():
                    require(git("ls-files", "-z", "--", ":(literal)" + name),
                            f"Assigned file missing from index: {name}")
    return tip


def check_ready(goal_id, level=None):
    with locked():
        folder = WORK / ident(goal_id)
        goal = read(folder / "current.md")[0]
        require(goal["state"] == "READY" and (not level or goal["level"] == level),
                "Goal is not READY at the required level")
        items = children(folder)
        if goal["level"] == "L2":
            independent(goal.get("reviewer"), items)
        require(goal.get("evidence") and current_tree(goal, items) == goal["index"], "Review is stale")
        return goal


def snapshot(goal_id):
    from gov import check_snapshot
    check_snapshot(goal_id)


def finish(goal_id):
    with locked():
        path = WORK / ident(goal_id) / "current.md"
        goal, body = read(path)
        merged = dev()
        parents = git("show", "-s", "--format=%P", merged).decode().split()
        require(goal["state"] == "READY" and parents == [goal["base"], goal["index"]]
                and git("rev-parse", merged + "^{tree}") == git("rev-parse", parents[1] + "^{tree}"),
                "dev merge does not match reviewed goal")
        goal.update(state="DONE", merge=merged)
        return save(path, goal, body, merged)


def independent(reviewer, items):
    reviewer = identity(reviewer)
    require(all(reviewer != identity(author) for t in items.values() for author in t["authors"]),
        "Independent reviewer required")


def transition(args, goal, items, record):
    state, target = record["state"], args.value
    graph = CHILD if args.task else GOAL
    if args.task and not (state == "PENDING" and target == "CANCELLED" and not args.actor):
        require(goal["state"] == "IMPLEMENTING" and args.actor == identity(record["owner"]),
                "Child requires its owner during IMPLEMENTING")
    if target == "CANCELLED" or target == "BLOCKED":
        require((state in graph or (state == "BLOCKED" and target == "CANCELLED"))
                and args.reason.strip(), "Active state and reason required")
        record["previous"] = state
    elif state == "BLOCKED":
        require(target == record["previous"], "Restore interrupted state first")
    else:
        require(target in graph.get(state, set()), f"Illegal transition: {state} -> {target}")
        if target in ("IN_PROGRESS", "VERIFIED"):
            require(not set(record["depends"]).intersection(stale(items))
                    and all(items[k]["state"] == "VERIFIED" for k in record["depends"]),
                    "Prerequisite not verified")
        if target == "IN_PROGRESS":
            record["authors"].append(identity(record["owner"]))
        if target == "IN_REVIEW":
            record["files"] = fingerprint(record)
        if target == "VERIFIED":
            independent(args.reviewer, items)
            require(args.evidence.strip(), "Verification evidence required")
            require(record["files"] == fingerprint(record), "Child changed during review")
            record.update(evidence=args.evidence, reviewer=args.reviewer)
        if target == "IMPLEMENTING":
            snapshot(goal["id"])
            confirm_base(goal)
            owners()
        if target == "REVIEWING":
            goal["index"] = current_tree(goal, items)
        if target in ("VERIFYING", "READY"):
            require(goal["index"] == current_tree(goal, items), "Review is stale")
            if target == "VERIFYING":
                if goal["level"] == "L2":
                    independent(args.reviewer, items)
                goal["reviewer"] = args.reviewer or "self"
            else:
                require(args.evidence.strip(), "Integration evidence required")
                goal["evidence"] = args.evidence
    record["state"] = target


def run(args):
    action, key = args.command, ident(args.goal)
    folder = safe(WORK / key)
    path = folder / "current.md"
    if action == "create":
        require(not folder.exists() and args.title and args.criteria, "New ID, title and criteria required")
        require((args.level == "L2") != bool(args.writes), "Only L1 requires --writes on the goal")
        owners((key, key, paths(args.writes)))
        source, base = baseline()
        record = dict(schema=1, id=key, state="PROPOSED", base=base, branch=source, level=args.level,
                      criteria=args.criteria, writes=args.writes, revision=0, history=[])
        return save(path, record, f"# {args.title}\n")
    goal, body = read(path)
    items = children(folder)
    if action in ("status", "resume"):
        report = {"goal": goal, "tasks": {k: t["state"] for k, t in items.items()}}
        if action == "resume":
            report.update(head=head(), stale=stale(items), owners=owners(),
                          changes=git("status", "--porcelain").decode().splitlines())
            report["base_changed"] = goal["base"] != dev()
            report["branch_changed"] = goal.get("branch") != branch()
            reviewing = goal["state"] in {"REVIEWING", "VERIFYING", "READY"}
            report["head_changed"] = reviewing and goal["index"] != report["head"]
            report["index_changed"] = reviewing and (report["head_changed"] or dirty())
            try:
                snapshot(key)
                report["snapshot"] = "valid"
            except ValueError as exc:
                report["snapshot"] = str(exc)
        return report
    if action == "clean":
        require(goal["state"] == "DONE", "Only clean completed goals")
        for task in items:
            (folder / "tasks" / (task + ".md")).unlink()
        path.unlink()
        for directory in [folder / "tasks", folder]:
            if directory.exists() and not any(directory.iterdir()):
                directory.rmdir()
        return {"cleaned": key}
    require(goal["state"] not in ("DONE", "CANCELLED"), "Goal closed")
    require(goal.get("branch") == branch(), "Switch to the goal branch")
    if action in ("assign", "add"):
        task = ident(args.value)
        require(goal["level"] == "L2" and task.casefold() != key.casefold() and goal["state"] in
                ("PROPOSED", "APPROVED", "DOCUMENTED", "IMPLEMENTING"), "Cannot assign now")
        path = safe(folder / "tasks" / (task + ".md"))
        if action == "add":
            require(not path.exists() and args.title and args.criteria, "New child, title and criteria required")
            require(set(args.depends) <= items.keys(), "Unknown dependency")
            record = dict(schema=1, id=task, depends=args.depends, criteria=args.criteria,
                          authors=[], revision=0, history=[])
            body = f"# {args.title}\n"
        else:
            record, body = read(path)
            require(record["state"] not in ("VERIFIED", "CANCELLED") and args.owner,
                    "Need new owner and unfinished child")
        require(args.owner.strip() or (not args.owner and not args.writes), "Missing owner")
        owners((key, task, paths(args.writes)))
        record.update(owner=args.owner, writes=args.writes,
                      state="ASSIGNED" if args.owner else "PENDING")
    elif action == "rebase":
        require(args.reason.strip(), "Explain reconciliation")
        _, base = baseline()
        for task, child in items.items():
            if child["state"] == "VERIFIED" or (
                    child["state"] == "BLOCKED" and child["previous"] == "VERIFIED"):
                child_path = folder / "tasks" / (task + ".md")
                child["state"] = "INVALIDATED"
                save(child_path, child, read(child_path)[1], args.reason)
        goal.update(base=base, state="PROPOSED")
        record = goal
    else:
        record = goal
        if args.task:
            path = folder / "tasks" / (ident(args.task) + ".md")
            record, body = read(path)
        transition(args, goal, items, record)
    return save(path, record, body, args.reason)


def main(argv):
    parser = argparse.ArgumentParser(prog="gov task", exit_on_error=False)
    parser.add_argument("command", choices=["create", "add", "assign", "transition",
                                            "status", "resume", "finish", "clean", "rebase"])
    parser.add_argument("goal")
    parser.add_argument("value", nargs="?")
    parser.add_argument("--level", choices=["L1", "L2"], default="L2")
    for arg in ["owner", "actor", "reviewer"]:
        parser.add_argument("--" + arg, type=identity)
    for arg in ["title", "criteria", "reason", "evidence", "task"]:
        parser.add_argument("--" + arg, default="")
    parser.add_argument("--writes", nargs="+", default=[])
    parser.add_argument("--depends", nargs="+", default=[])
    parser.add_argument("--revision", type=int)
    try:
        args = parser.parse_args(argv)
        args.owner = args.owner or ""
        if args.command == "finish":
            return finish(args.goal)
        with locked():
            if args.revision is not None:
                folder = WORK / ident(args.goal)
                child = args.value if args.command == "assign" else args.task
                path = folder / "tasks" / (ident(child) + ".md") if child else folder / "current.md"
                require(read(path)[0]["revision"] == args.revision, "Stale revision")
            return run(args)
    except (argparse.ArgumentError, KeyError, TypeError, OSError, yaml.YAMLError,
            subprocess.CalledProcessError) as exc:
        raise ValueError(f"Cannot execute task command: {exc}") from exc
