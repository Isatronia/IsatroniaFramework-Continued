"""Local, recoverable coordination records. Claims use repository-relative paths."""
import argparse
import hashlib
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path, PureWindowsPath

import yaml

import documents
import storage

GOAL = {
    "PROPOSED": {"APPROVED"},
    "APPROVED": {"DOCUMENTED"},
    "DOCUMENTED": {"IMPLEMENTING"},
    "IMPLEMENTING": {"DOCUMENTED", "REVIEWING"},
    "REVIEWING": {"IMPLEMENTING", "DOCUMENTED", "VERIFYING"},
    "VERIFYING": {"IMPLEMENTING", "DOCUMENTED", "READY"},
    "READY": set(),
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
    return storage.goal_id(value)


def criterion_ids(value):
    tokens = re.findall(r"(?<![A-Za-z0-9_])AC[-_]*[0-9]+[A-Za-z0-9_-]*", value)
    require(tokens and value.strip().startswith(tokens[0]), "Start criteria with AC01-style IDs")
    for token in tokens:
        storage.local_id(token, "AC")
    return set(tokens)


def paths(names, *, local=True):
    for name in names:
        require(name and "\\" not in name and not PureWindowsPath(name).drive
                and not any(part in ("", ".", "..") or reserved(part)
                            for part in name.split("/"))
                and name.split("/")[0].casefold() != ".git"
                and not (name.casefold() + "/").startswith(".agents/work/"),
                f"Invalid file path: {name}")
        if local:
            require(not safe(Path(name)).is_dir(), f"Claim files, not directories: {name}")
    return names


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
            and data.get("id") == (path.parent.name if path.name == "current.md" else path.stem),
            f"Invalid record: {path}")
    paths(data["writes"], local=False)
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
    return {storage.local_id(p.stem, "T"): read(p)[0] for p in safe(folder / "tasks").glob("*.md")}


def owners(extra=None, new_branch=None):
    here = storage.worktree()
    claims = {}
    active_branches = set()
    for path in storage.root().glob("*/current.md"):
        folder = path.parent
        goal = read(path)[0]
        if goal["state"] in ("DONE", "CANCELLED"):
            continue
        active_branches.add(goal["branch"])
        if goal["state"] == "READY":
            continue
        for item in [goal, *children(folder).values()]:
            if item["state"] != "CANCELLED":
                claims[(folder.name, item["id"])] = (goal.get("worktree", here), item["writes"])
    if extra:
        claims[extra[:2]] = (here, extra[2])
    used = {}
    remote = {}
    for key, (tree, files) in claims.items():
        for name in files:
            norm = name.casefold()
            if tree != here:
                remote[norm] = key
                continue
            require(norm not in used, f"Duplicate claim: {name} by {key} and {used.get(norm)}")
            used[norm] = key
    for name in used.keys() & remote.keys():
        print(f"Warning: {name} also assigned in another worktree to {remote[name]}", file=sys.stderr)
    if new_branch:
        require(new_branch not in active_branches, "Use a separate branch for each main goal")
    return used


def fingerprint(record):
    return {name: digest(Path(name).read_bytes()) if Path(name).exists() else None
            for name in paths(record["writes"])}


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
    if goal["state"] != "READY":
        owners()
    claims = {name.casefold() for t in [goal, *items.values()]
              if t is goal or t["state"] == "VERIFIED" for name in t["writes"]}
    start = goal.get("start", goal["base"])
    require(git("merge-base", start, tip).decode().strip() == start, "Review baseline missing")
    def delta(before, after):
        raw = git("diff", "--no-renames", "--name-only", "-z", before, after, "--")
        return set(raw.decode().split("\0")) - {""}

    changed = delta(start, tip)
    original_base = goal.get("start_base", goal["base"])
    if original_base != goal["base"]:
        # Exclude only upstream changes reproduced exactly on the reconciled topic.
        changed -= delta(original_base, goal["base"]) - delta(goal["base"], tip)
    require(changed, "No committed changes to integrate")
    for name in sorted(changed):
        require(name.casefold() in claims, f"No verified assignment for {name}")
    for t in [goal, *items.values()]:
        if t["state"] == "VERIFIED" or t is goal:
            for name in paths(t["writes"]):
                if Path(name).exists():
                    require(git("ls-files", "-z", "--", ":(literal)" + name),
                            f"Assigned file missing from index: {name}")
    return tip


def check_ready(goal_id, level=None):
    import groups
    return groups.check_ready(goal_id, level)


def snapshot(goal_id):
    from gov import check_snapshot
    check_snapshot(goal_id)


def finish(goal_id):
    import groups
    return groups.finish(goal_id)


def independent(reviewer, items):
    reviewer = identity(reviewer)
    require(all(reviewer != identity(author) for t in items.values() for author in t["authors"]),
        "Independent reviewer required")


def transition(args, goal, items, record):
    state, target = record["state"], args.value
    graph = CHILD if args.task else GOAL
    if not args.task and state == "READY":
        require(target == "CANCELLED", "Use a corrective goal after READY")
    if not args.task and target == "CANCELLED":
        import groups
        groups.cancel(goal)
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
                require(args.outcome.strip() and len(args.outcome.splitlines()) == 1,
                        "One-line outcome required")
                goal.update(evidence=args.evidence, outcome=args.outcome.strip())
    record["state"] = target


def validate_questions(questions):
    for question in questions:
        storage.local_id(question, "Q")
    require(len(set(questions)) == len(questions), "Duplicate question")


def create(args):
    import groups
    proposal = args.command == "propose"
    if proposal:
        require(args.goal == "AUTO" and not (args.approved or args.inherit or args.owner or args.writes),
                "Use propose AUTO without approval or ownership")
        source, base = None, dev()
    else:
        source, base = baseline()
    require(args.title.strip() and len(args.title.splitlines()) == 1, "One-line title required")
    require(proposal or (args.level == "L2") != bool(args.writes), "Only L1 requires --writes on the goal")
    criterion_ids(args.criteria)
    validate_questions(args.questions)
    correction = re.fullmatch(r"(G[0-9]+)[A-Z+]", args.goal)
    require(proposal or args.approved or (correction and args.inherit), "Approval required")
    record = dict(schema=1, state="PROPOSED" if proposal else "APPROVED",
                  title=args.title, base=base, branch=source, worktree=None if proposal else storage.worktree(),
                  level=args.level, criteria=args.criteria, questions=args.questions,
                  writes=args.writes, revision=0, history=[])
    if not proposal:
        record["approval"] = "user" if args.approved else "inherited"
    if correction:
        group = groups.records(correction[1])
        require(group and all(item["state"] == "READY" for item in group),
                "Earlier goals must be READY or cancelled")
        previous = group[-1]
        confirm_base(previous)
        require(previous["worktree"] == record["worktree"] and groups.checked_tip(group) == head()
                and not dirty(), "Create a correction on the reviewed worktree and tip")
        require(previous["level"] != "L2" or args.level == "L2", "Cannot lower review level")
        record.update(primary=correction[1], start=head(), start_base=base)
    owners((args.goal, args.goal, paths(args.writes)), None if correction else source)
    key = storage.allocate(args.goal)
    path = safe(storage.root() / key / "current.md")
    require(not path.parent.exists(), "Goal already exists")
    record["id"] = key
    result = save(path, record, f"# {args.title}\n")
    storage.register(key)
    return result


def proposal_action(args, goal, path, body, items):
    """Unbound proposals have no implementation rights, even in their originating tree."""
    require(not args.task and not args.inherit and not args.owner, "Invalid proposal action")
    if args.command == "revise":
        require(args.reason.strip() and (args.title or args.criteria or args.level or args.questions),
                "Describe the revision")
        require(not any((args.value, args.writes, args.approved, args.depends, args.actor,
                         args.reviewer, args.evidence, args.outcome)), "Unsupported revision option")
        goal.setdefault("revisions", []).append({
            field: goal[field] for field in ("revision", "title", "criteria", "level", "questions")
        })
        if args.level:
            require(args.level != "L1" or not items, "L1 cannot have child tasks")
            goal["level"] = args.level
        if args.questions:
            validate_questions(args.questions)
            require(set(goal["questions"]) <= set(args.questions), "Preserve existing question IDs")
            goal["questions"] = args.questions
        if args.title:
            require(args.title.strip() and len(args.title.splitlines()) == 1, "One-line title required")
            goal["title"] = args.title
            body = f"# {args.title}\n" + body.partition("\n")[2]
        if args.criteria:
            require(criterion_ids(goal["criteria"]) <= criterion_ids(args.criteria),
                    "Preserve existing criterion IDs")
            goal["criteria"] = args.criteria
    else:
        require(args.command == "transition", "Proposals must be approved before implementation")
        if args.value == "CANCELLED":
            require(args.reason.strip() and not args.writes, "Cancellation reason required")
        else:
            require(args.value == "APPROVED" and args.approved, "Explicit approval required")
            source, base = baseline()
            require(head() == base and not dirty(), "Use a clean topic at dev")
            require((goal["level"] == "L2") != bool(args.writes), "Only L1 requires --writes")
            key = goal["id"]
            owners((key, key, paths(args.writes)), source)
            goal.update(approval="user", base=base, branch=source,
                        worktree=storage.worktree(), writes=args.writes)
        goal["state"] = args.value
    return save(path, goal, body, args.reason)


def run(args):
    action = args.command
    if action in ("create", "propose"):
        return create(args)
    key = ident(args.goal)
    folder = safe(storage.root() / key)
    path = folder / "current.md"
    goal, body = read(path)
    items = children(folder)
    if action in ("status", "resume"):
        report = {"goal": goal, "tasks": {k: t["state"] for k, t in items.items()}}
        if action == "resume":
            report.update(head=head(), stale=stale(items), owners=owners(),
                          changes=git("status", "--porcelain").decode().splitlines())
            report["base_changed"] = goal["base"] != dev()
            report["branch_changed"] = goal.get("branch") is not None and goal["branch"] != branch()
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
        if goal.get("outcome"):
            import groups
            require(all(item["state"] in ("DONE", "CANCELLED")
                        for item in groups.records_with_cancelled(goal.get("primary", key))),
                    "Finish the entire group before cleanup")
        storage.retire(key)
        for task in items:
            (folder / "tasks" / (task + ".md")).unlink()
        path.unlink()
        for directory in [folder / "tasks", folder]:
            if directory.exists() and not any(directory.iterdir()):
                directory.rmdir()
        return {"cleaned": key}
    require(goal["state"] not in ("DONE", "CANCELLED"), "Goal closed")
    if goal["state"] == "BLOCKED" and goal.get("previous") == "PROPOSED":
        require(action == "transition" and not args.task and args.value in ("PROPOSED", "CANCELLED"),
                "Restore the interrupted proposal first")
    if goal["state"] == "PROPOSED":
        if action == "add":
            require(not (args.owner or args.writes or args.task), "Proposal tasks must be unassigned")
        elif goal.get("branch") is None:
            return proposal_action(args, goal, path, body, items)
        else:
            require(action == "transition" and not args.task and args.value in ("APPROVED", "CANCELLED"),
                    "Approve or cancel the legacy proposal")
            if args.value == "APPROVED":
                require(args.approved, "Explicit approval required")
                goal["approval"] = "user"
                if not goal.get("title"):
                    goal["title"] = body.splitlines()[0].lstrip("# ") if body else ""
                    require(goal["title"].strip(), "Missing legacy proposal title")
    if goal["state"] != "PROPOSED" or goal.get("branch") is not None:
        require(action != "revise", "Only unbound proposals can be revised")
        require(goal.get("worktree", storage.worktree()) == storage.worktree(), "Wrong worktree")
        require(goal.get("branch") == branch(), "Switch to the goal branch")
    if action in ("assign", "add"):
        task = storage.local_id(args.value, "T")
        require(goal["level"] == "L2" and task.casefold() != key.casefold() and goal["state"] in
                ("PROPOSED", "APPROVED", "DOCUMENTED", "IMPLEMENTING"), "Cannot assign now")
        path = safe(folder / "tasks" / (task + ".md"))
        if action == "add":
            require(not path.exists() and args.title and args.criteria, "New child, title and criteria required")
            criterion_ids(args.criteria)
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
        import groups
        require(groups.records(key)[-1]["id"] == key, "Reconcile the latest effective goal")
        _, base = baseline()
        require(goal["state"] != "READY" or base != goal["base"],
                "Use a corrective goal after READY")
        for task, child in items.items():
            if child["state"] == "VERIFIED" or (
                    child["state"] == "BLOCKED" and child["previous"] == "VERIFIED"):
                child_path = folder / "tasks" / (task + ".md")
                child["state"] = "INVALIDATED"
                save(child_path, child, read(child_path)[1], args.reason)
        goal.update(base=base, state="APPROVED")
        record = goal
    else:
        record = goal
        if args.task:
            path = folder / "tasks" / (storage.local_id(args.task, "T") + ".md")
            record, body = read(path)
        transition(args, goal, items, record)
    return save(path, record, body, args.reason)


def main(argv):
    parser = argparse.ArgumentParser(prog="gov task", exit_on_error=False)
    parser.add_argument("command", choices=["create", "propose", "revise", "add", "assign", "transition",
                                            "status", "resume", "finish", "clean", "rebase"])
    parser.add_argument("goal")
    parser.add_argument("value", nargs="?")
    parser.add_argument("--level", choices=["L1", "L2"])
    for arg in ["owner", "actor", "reviewer"]:
        parser.add_argument("--" + arg, type=identity)
    for arg in ["title", "criteria", "reason", "evidence", "task"]:
        parser.add_argument("--" + arg, default="")
    parser.add_argument("--writes", nargs="+", default=[])
    parser.add_argument("--depends", nargs="+", default=[])
    parser.add_argument("--revision", type=int)
    approval = parser.add_mutually_exclusive_group()
    approval.add_argument("--approved", action="store_true")
    approval.add_argument("--inherit", action="store_true")
    parser.add_argument("--outcome", default="")
    parser.add_argument("--questions", nargs="+", default=[])
    try:
        args = parser.parse_args(argv)
        if args.command in ("create", "propose") and args.level is None:
            args.level = "L2"
        args.owner = args.owner or ""
        if args.command == "finish":
            return finish(args.goal)
        with storage.lock():
            if args.revision is not None:
                folder = storage.root() / ident(args.goal)
                child = args.value if args.command == "assign" else args.task
                path = folder / "tasks" / (storage.local_id(child, "T") + ".md") if child else folder / "current.md"
                require(read(path)[0]["revision"] == args.revision, "Stale revision")
            return run(args)
    except (argparse.ArgumentError, KeyError, TypeError, OSError, yaml.YAMLError,
            subprocess.CalledProcessError) as exc:
        raise ValueError(f"Cannot execute task command: {exc}") from exc
