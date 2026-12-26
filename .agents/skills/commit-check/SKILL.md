---
name: commit-check
description: Stage and commit one coherent change on a local topic branch, including documentation and implementation commits.
---
# Commit one unit

Apply the [commit protocol](../../../docs/development/workflow.md#commit-protocol). An assigned worker reports completed paths, evidence and remaining dependencies to the coordinator. The coordinator checks ownership and commits promptly within the approved scope.

Use explicit paths or selected hunks. Check the staged diff for unrelated edits, unnecessary artifacts, incomplete dependencies and unintended deletions. If work is mixed, select just the completed unit and preserve other work. Run the checks relevant to that unit.

```powershell
git status --short
git diff --cached --check
git diff --cached
```

Write a conventional subject naming the outcome. Explain the motivation in the body when useful. After committing, inspect `git show --stat -1` and the working tree. Leave the active goal open. Use [integration-check](../integration-check/SKILL.md) when the entire goal is ready.
