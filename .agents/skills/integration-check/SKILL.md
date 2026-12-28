---
name: integration-check
description: Verify a complete local topic and merge the reviewed commit into dev. Coordinator only, after independent candidate review and explicit user approval.
---

# Integrate a goal

Apply [integration and release](../../../docs/development/workflow.md#integration-and-release). Use the [CLI setup](../../../docs/development/tools.md) from the repository root. Check `git status -sb`, `git branch --show-current`, `git log --oneline dev..HEAD` and `git diff --check dev HEAD`. Confirm untracked files are unrelated. Inspect the whole diff and individual commits for ownership, necessity and atomicity. If dev moved, follow [recovery](../../../docs/development/tasks.md#recover).

Use the latest effective goal. Match earlier acceptances to their reviewed commits. Verify the combined branch at its final tip and confirm cancelled corrections left no changes. Apply the [review policy](../../../docs/development/workflow.md#review). For tracked goals require READY first. At every level require a separate [independent review](../independent-review/SKILL.md) of the final candidate against dev. Stop unless the verdict is PASS and the user then explicitly approved integrating this candidate. Check both commit IDs against the review and approval context. If either changed, repeat review and obtain new approval. Run `Invoke-Governance verify` and stop on failure.

For a new topic, replace the example ID, branch and verification summary with actual values. Omit the cleanup option for a pre-existing branch and omit the goal for L0.

```powershell
Invoke-Governance integrate --target dev --goal G01 --delete-topic feat/example --verification "AC01 passed in Debug and Release"
git show -s --format="%H %P %B" dev
```

Confirm both parents, the checked tree, and the title, outcome, verification and DONE state of every integrated goal before cleaning the matching records. If interrupted after dev advanced, inspect the merge and use task finish only when it matches. Stop before any unauthorized push or release.
