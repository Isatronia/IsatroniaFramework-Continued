"""Cheap checks for local commits. No goal state is consumed here."""
from pathlib import Path
import re

import gov


def check_paths(names):
    for name in names:
        path = name.casefold()
        if (path.startswith((".agents/work/", "out/", "tools/governance/.venv/"))
                or "__pycache__" in path.split("/")):
            raise ValueError("Local work or generated output: " + name)


def check_subject(subject):
    if subject.startswith("Merge ") and Path(
            gov.git("rev-parse", "--git-path", "MERGE_HEAD").decode().strip()).is_file():
        return
    if len(subject) >= 72 or not re.fullmatch(r"[a-z]+(?:\([^)]+\))?!?: \S.*", subject):
        raise ValueError("Expected conventional subject under 72 characters")


def run(argv):
    match argv:
        case ["post-commit"]:
            return {"commit": "recorded"}
        case ["pre-commit" | "pre-merge-commit"] | ["commit-msg", _]:
            branch = gov.git("branch", "--show-current").decode().strip()
            if branch.casefold() in {"dev", "master"}:
                raise ValueError(f"Protected branch {branch}: use integration or release")
            if argv[0] == "commit-msg":
                text = Path(argv[1]).read_text(encoding="utf8")
                check_subject(text.partition("\n")[0])
            else:
                check_paths(gov.names("diff", "--cached", "--name-only",
                                      "--no-renames", "--diff-filter=d"))
            return {"checked": argv[0]}
        case _:
            raise ValueError("Unknown hook or missing commit message path")
