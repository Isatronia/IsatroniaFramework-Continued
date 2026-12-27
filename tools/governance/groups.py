"""Goal groups share a topic branch, but every review covers its own committed delta."""
import re

import storage
import tasks


def records(key):
    primary = re.fullmatch(r"(G[0-9]+)[A-Z]?", storage.goal_id(key))[1]
    paths = sorted(storage.root().glob(primary + "*/current.md"))
    group = [tasks.read(path)[0] for path in paths
             if re.fullmatch(primary + "[A-Z]?", path.parent.name)]
    tasks.require(group and group[0]["id"] == primary, "Missing main goal")
    return [item for item in group if item["state"] != "CANCELLED"]


def tree(commit):
    return tasks.git("rev-parse", commit + "^{tree}")


def checked_tip(group):
    """Committed reverts of cancelled corrections may restore a reviewed tree."""
    tip = group[-1]["index"]
    for item in records_with_cancelled(group[0]["id"]):
        if item["id"] > group[-1]["id"] and item.get("restored"):
            tasks.require(item["state"] == "CANCELLED" and tree(item["restored"]) == tree(tip),
                          "Cancelled correction changed the reviewed tree")
            tip = item["restored"]
    return tip


def records_with_cancelled(primary):
    return [tasks.read(p)[0] for p in sorted(storage.root().glob(primary + "[A-Z]/current.md"))]


def summary(goal):
    title = goal.get("title")
    if not title:
        path = storage.root() / goal["id"] / "current.md"
        title = tasks.read(path)[1].splitlines()[0].lstrip("# ")
    return dict(id=goal["id"], title=title, outcome=goal["outcome"], evidence=goal["evidence"])


def cancel(goal):
    group = records(goal["id"])
    tasks.require(group[-1]["id"] == goal["id"], "Cancel later corrections first")
    if "start" in goal:
        tip = tasks.head()
        tasks.require(not tasks.dirty() and tree(tip) == tree(goal["start"])
                      and tasks.git("merge-base", goal["start"], tip).decode().strip() == goal["start"],
                      "Restore the pre-correction tree before cancellation")
        goal["restored"] = tip


def check_ready(key, level=None):
    """Only the final snapshot must equal HEAD. Prior acceptances stay bound to their commits."""
    with storage.lock():
        group = records(key)
        tasks.require(group and group[-1]["id"] == key, "Prepare the latest effective READY goal")
        last = group[-1]
        tasks.require(not level or last["level"] == level, "Incorrect review level")
        summaries = []
        for goal in group:
            tasks.require(goal["state"] == "READY" and goal["branch"] == last["branch"]
                          and goal.get("evidence"), "All effective goals must be READY")
            result = goal["results"][-1]
            tasks.require(result["at"] == goal["index"] and result["evidence"] == goal["evidence"]
                          and result["reviewer"] == goal["reviewer"]
                          and tasks.git("merge-base", goal["index"], "HEAD").decode().strip() == goal["index"],
                          "Review is stale")
            folder = storage.root() / goal["id"]
            items = tasks.children(folder)
            if goal["level"] == "L2":
                tasks.independent(goal.get("reviewer"), items)
            if goal is last:
                tasks.require(tasks.current_tree(goal, items) == checked_tip(group), "Review is stale")
            summaries.append(summary(goal))
        return dict(last, summaries=summaries, index=tasks.head())


def finish(key):
    """Allow replay after a crash between atomic per-record updates."""
    import gates
    with storage.lock():
        group = records(key)
        merged = tasks.dev()
        parents = tasks.git("show", "-s", "--format=%P", merged).decode().split()
        tasks.require(group and key in {item["id"] for item in group}
                      and all(item["state"] == "READY" or
                              (item["state"] == "DONE" and item["merge"] == merged) for item in group)
                      and parents == [group[-1]["base"], checked_tip(group)]
                      and tree(merged) == tree(parents[1]), "dev merge does not match reviewed goal")
        message = tasks.git("show", "-s", "--format=%B", merged).decode()
        for goal in group:
            tasks.require("\n" + gates.goal_summary(summary(goal)) in message,
                          "Missing integration summary for " + goal["id"])
        for goal in group:
            if goal["state"] == "READY":
                path = storage.root() / goal["id"] / "current.md"
                goal.update(state="DONE", merge=merged)
                tasks.save(path, goal, tasks.read(path)[1], merged)
        return group[-1]
