---
name: commit-check
description: Check staged changes and evidence before a requested commit, then confirm the outcome.
---
# Check a commit

Use the [commit protocol](../../../docs/development/workflow.md#commit-protocol) and the relevant [task state](../../../docs/development/tasks.md). Match the staged paths to the accepted unit. Confirm the diff still matches what was reviewed, including deletions, renamed files, translations and sidecars.

```powershell
git status --short
git diff --cached --check
git diff --cached
uv run --project tools/governance --locked python tools/governance/gov.py verify
```

Stop on a failed check. Report the failing command and path. Return changed evidence to review. Check the proposed subject and supporting lines against the actual results and any approved exemption.

After an authorized commit, inspect `git show --stat -1` and the working tree. Confirm the task state reflects that commit before reporting completion. Use the documented recovery procedure if the post-commit step did not finish.
