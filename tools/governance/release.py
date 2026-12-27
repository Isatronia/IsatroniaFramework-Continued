"""Publish a validated dev locally. The cycle journal spans Git and task storage."""
import re

import atomic
import gates
import gov
import storage
import tasks


def resolve(ref):
    return gov.git("rev-parse", "--verify", ref).decode().strip()


def version(tag):
    component = r"(0|[1-9][0-9]*)"
    match = re.fullmatch("v" + r"\.".join([component] * 3), tag)
    return tuple(map(int, match.groups())) if match else None


def check_closed(dev):
    missing = set(storage.cycle()["records"]) - {p.name for p in storage.root().iterdir()}
    if missing:
        raise ValueError(f"Missing goal records: {sorted(missing)}")
    for folder in storage.root().iterdir():
        folder = tasks.safe(folder)
        if not folder.is_dir() or not (folder / "current.md").is_file():
            raise ValueError(f"Incomplete goal record: {folder}")
        goal = tasks.read(folder / "current.md")[0]
        if any(p.name not in ("current.md", "tasks") for p in folder.iterdir()):
            raise ValueError(f"Unexpected files in {folder}")
        children = tasks.safe(folder / "tasks")
        if children.exists():
            for child in children.iterdir():
                if child.suffix != ".md" or not tasks.safe(child).is_file():
                    raise ValueError(f"Unexpected child file: {child}")
                storage.task_id(child.stem)
                tasks.read(child)
        if goal["state"] not in ("DONE", "CANCELLED"):
            raise ValueError("Open goal: " + goal["id"])
        if goal.get("merge") and not gov.ancestor(goal["merge"], dev):
            raise ValueError("Goal missing from dev: " + goal["id"])
        # Migrated goals predate mandatory summaries. Never synthesize their outcomes.
        if goal["state"] == "DONE" and "approval" in goal:
            message = gov.git("show", "-s", "--format=%B", goal["merge"]).decode()
            if "\n" + gates.goal_summary(goal) not in message:
                raise ValueError("Missing integration summary for " + goal["id"])


def validate_candidate(previous, tag, master, dev):
    check_closed(dev)

    tagged = gov.git("tag", "--points-at", master).decode().splitlines()
    if previous and previous not in tagged:
        raise ValueError("Previous release tag no longer identifies master")
    for name in gov.git("tag", "--list").decode().splitlines():
        if name.casefold() == tag.casefold() or (version(name) and version(name) >= version(tag)):
            raise ValueError("Expected a newer unused release tag")

    # After a release, master itself need not be in dev. Its released tree must be.
    base = master
    if not gov.ancestor(master, dev):
        parents = gov.git("show", "-s", "--format=%P", master).decode().split()
        if (not any(version(name) for name in tagged) or len(parents) != 2
                or resolve(parents[1]+"^{tree}") != resolve(master+"^{tree}")
                or not gov.ancestor(parents[1], dev)):
            raise ValueError("Reconcile master with dev before release")
        base = parents[1]
    if resolve(master+"^{tree}") == resolve(dev+"^{tree}"):
        raise ValueError("No release changes")

    changed = gov.names("diff", "--no-renames", "--name-only", base, dev)
    files = gov.index()
    gov.validate(files, changed)
    atomic.check_paths(gov.names("log", "--format=", "--no-renames", "--name-only",
                                 "--diff-filter=AM", "--diff-merges=first-parent", base+".."+dev)
                       | changed.intersection(files))


def stage(tag, verification, master, dev):
    message = f"Merge branch 'dev' into master\n\nRelease: {tag}\nVerification: {verification}\n"
    merge = gov.git("commit-tree", resolve(dev+"^{tree}"), "-p", master, "-p", dev,
                    data=message.encode()).decode().strip()
    tagger = gov.git("var", "GIT_COMMITTER_IDENT").decode().strip()
    annotation = f"object {merge}\ntype commit\ntag {tag}\ntagger {tagger}\n\nRelease {tag}\n"
    oid = gov.git("mktag", data=annotation.encode()).decode().strip()
    return dict(tag=tag, dev=dev, master=master, merge=merge, object=oid)


def publish(tag, verification):
    if not version(tag) or not verification or len(verification.splitlines()) != 1:
        raise ValueError("Specify vMAJOR.MINOR.PATCH and a single verification summary")
    if tasks.branch() != "dev" or gov.git("status", "--porcelain"):
        raise ValueError("Release requires clean dev")
    if b"branch refs/heads/master" in gov.git("worktree", "list", "--porcelain").splitlines():
        raise ValueError("master is checked out in another worktree")
    cycle = storage.cycle()
    master, dev = resolve("refs/heads/master"), tasks.dev()
    pending = cycle.get("release")
    if not pending:
        validate_candidate(cycle.get("tag"), tag, master, dev)
        pending = stage(tag, verification, master, dev)
        pending["files"] = storage.inventory()
        cycle["release"] = pending
        storage.save_cycle(cycle)
    if (tag, dev) != (pending["tag"], pending["dev"]):
        raise ValueError("Resume the pending release with its original tag and dev")

    merge, oid = pending["merge"], pending["object"]
    if master == pending["master"]:
        # Git rejects the whole transaction if either branch moved or the tag exists.
        transaction = (f"verify refs/heads/dev {dev}\n"
                       f"update refs/heads/master {merge} {master}\n"
                       f"create refs/tags/{tag} {oid}\n")
        gov.git("update-ref", "-m", "Release "+tag, "--stdin", data=transaction.encode())
    if (resolve("refs/heads/master"), resolve("refs/tags/"+tag),
            resolve("refs/tags/"+tag+"^{commit}")) != (merge, oid, merge):
        raise ValueError("Unexpected release refs, inspect before recovery")
    storage.reset(tag)
    return {"released": tag, "merge": merge, "source": dev}
