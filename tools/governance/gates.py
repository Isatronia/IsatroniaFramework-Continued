"""Bind integration to a committed specification and the complete topic history."""
import argparse
import json
from pathlib import Path
import subprocess

import gov
import tasks


def delta(base, head):
    return gov.names("diff", "--no-renames", "--name-only", base, head)


def prepare(args):
    name, base = tasks.baseline()
    if (args.level == "L0") != (args.goal is None):
        raise ValueError("Use --goal for L1 and L2 only")
    if args.level != "L0":
        tasks.ident(args.goal)
        goal = tasks.main(["status", args.goal])["goal"]
        if (goal["level"] != args.level or goal["state"] != "DOCUMENTED"
                or goal["base"] != base or goal["branch"] != name):
            raise ValueError("Expected matching DOCUMENTED goal and dev baseline")
    if (gov.names("diff", "--name-only", "HEAD", "--", "docs/")
            or gov.names("diff", "--cached", "--name-only", "HEAD", "--", "docs/")
            or gov.names("ls-files", "--others", "--exclude-standard", "--", "docs/")):
        raise ValueError("Commit formal pages and sidecars before implementation")
    head = tasks.head()
    files = gov.index()
    gov.validate(files, set())
    for path in args.docs:
        if path not in files or not path.startswith("docs/") or path != gov.related(path)+".md":
            raise ValueError("Expected English page: " + path)
    scope = [gov.related(n) for n in args.docs]
    reason = args.reason.strip()
    if len(reason.splitlines()) > 1:
        raise ValueError("Use a one-line exemption")
    changes = delta(base, head)
    check_scope(changes, scope, reason)
    doc_commit = gov.git("log", "-1", "--format=%H", base+".."+head, "--", "docs/").decode().strip()
    if not reason and not doc_commit:
        raise ValueError("Missing documentation commit")
    record = dict(head=head, base=base, branch=name, documentation=doc_commit,
                  level=args.level, goal=args.goal, reason=reason, scope=scope,
                  hashes=gov.hashes(files, scope))
    target = gov.snapshot_path()
    tmp = target.with_suffix(".tmp")
    tmp.write_text(json.dumps(record), "utf8")
    tmp.replace(target)
    return {"prepared": args.level, "base": base, "documentation": doc_commit, "goal": args.goal}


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
    import atomic
    name, base = tasks.baseline()
    head = tasks.head()
    record = load()
    goal = record["goal"]
    if tasks.dirty():
        raise ValueError("Commit tracked changes before integration")
    files = gov.index()
    gov.check_snapshot(goal, files)
    gov.check_snapshot(goal)
    changed = delta(base, head)
    if not changed:
        raise ValueError("No changes relative to dev")
    check_scope(changed, record["scope"], record["reason"])
    gov.validate(files, changed)
    # A generated file added and removed inside a topic still travels in its history.
    paths = gov.names("log", "--format=", "--no-renames", "--name-only", "--diff-filter=AM",
                      "--diff-merges=first-parent", base+".."+head)
    atomic.check_paths(paths | changed.intersection(files))
    if goal:
        ready = tasks.check_ready(goal, record["level"])
        if ready["index"] != head or ready["base"] != base or ready["branch"] != name:
            raise ValueError("Reviewed goal does not match the candidate")
    if (tasks.dev(), tasks.branch(), tasks.head()) != (base, name, head):
        raise ValueError("Integration candidate changed")
    return dict(verified=record["level"], goal=goal, branch=name, base=base,
                head=head, reason=record["reason"])


def integrate(args):
    result = verify()
    if args.goal != result["goal"]:
        raise ValueError("Specify the prepared goal")
    evidence = args.verification.strip()
    if not evidence or len(evidence.splitlines()) != 1:
        raise ValueError("Supply a single verification summary")
    base, head, name = result["base"], result["head"], result["branch"]
    if args.delete_topic is not None and args.delete_topic != name:
        raise ValueError("Cleanup must name the current topic exactly")
    if b"branch refs/heads/dev" in gov.git("worktree", "list", "--porcelain").splitlines():
        raise ValueError("dev is checked out in another worktree")
    # dev must be an ancestor, so a no-ff merge has exactly the verified topic tree.
    tree = gov.git("rev-parse", head+"^{tree}").decode().strip()
    body = f"Merge branch '{name}' into dev\n\nVerification: {evidence}\n"
    if result["reason"]:
        body += "Docs-Impact: " + result["reason"] + "\n"
    if args.goal:
        body += "Goal: " + args.goal + "\n"
    merge = gov.git("commit-tree", tree, "-p", base, "-p", head, data=body.encode()).decode().strip()
    transaction = (f"verify refs/heads/{name} {head}\n"
                   f"update refs/heads/dev {merge} {base}\n")
    gov.git("update-ref", "-m", "Reviewed integration of "+name, "--stdin", data=transaction.encode())
    if args.goal:
        tasks.finish(args.goal)
    gov.snapshot_path().unlink()
    gov.git("switch", "dev")
    if args.delete_topic and gov.ancestor(head, "refs/heads/dev") and tasks.branch() == "dev":
        gov.git("update-ref", "-d", "refs/heads/"+name, head)
    return {"integrated": merge, "source": head, "branch": name}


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
    merge = sub.add_parser("integrate")
    merge.add_argument("--target", choices=["dev"], required=True)
    merge.add_argument("--verification", required=True)
    merge.add_argument("--goal")
    merge.add_argument("--delete-topic", metavar="NEW_BRANCH")
    args = parser.parse_args(argv)
    if args.cmd == "prepare":
        return prepare(args)
    if args.cmd == "verify":
        return verify()
    if args.cmd == "install-hooks":
        return install()
    return integrate(args)
