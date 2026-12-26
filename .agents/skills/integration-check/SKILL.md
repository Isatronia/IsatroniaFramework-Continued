---
name: integration-check
description: Verify a complete local topic and merge the reviewed commit into dev. Use after the last atomic commit.
---

# Integrate a goal

Apply [integration and release](../../../docs/development/workflow.md#integration-and-release). Use the [CLI setup](../../../docs/development/tools.md) from the repository root. Check `git status -sb`, `git branch --show-current`, `git log --oneline dev..HEAD` and `git diff --check dev HEAD`. Confirm untracked files are unrelated. Inspect the whole diff and individual commits for ownership, necessity and atomicity. If dev moved, follow [recovery](../../../docs/development/tasks.md#recover).

Match all acceptance evidence to the current tip. Apply the [review policy](../../../docs/development/workflow.md#review). Use an [independent reviewer](../independent-review/SKILL.md) when required. Resolve every blocking finding and repeat affected checks before READY. Run `Invoke-Governance verify` and stop on failure.

For a new topic, replace the example ID, branch and verification summary with actual values. Omit the cleanup option for a pre-existing branch and omit the goal for L0.

```powershell
Invoke-Governance integrate --target dev --goal G01 --delete-topic feat/example --verification "AC-01 passed in Debug and Release"
git show -s --format="%H %P %B" dev
```

Confirm both parents, the checked tree, and DONE before cleaning the matching records. If interrupted after dev advanced, inspect the merge and use task finish only when it matches. Stop before any unauthorized push or release.
