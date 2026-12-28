---
name: task-execution
description: Start or resume assigned work, reconcile interruptions and hand off verified results.
---
# Execute assigned work

Read the [task lifecycle](../../../docs/development/tasks.md) and [change protocol](../../../docs/development/workflow.md). For an existing goal substitute its ID in the following commands from the repository root.

```powershell
uv run --project tools/governance --locked python tools/governance/gov.py task resume G01
git status --short
```

Read governance/work under the directory returned by git rev-parse --git-common-dir. At PROPOSED return the proposal for user review and stop. At READY follow the [handoff rule](../../../docs/development/workflow.md#integration-and-release). Even if coordinating implementation, report the dev baseline, candidate and evidence and stop. Do not integrate, finish or clean up. Keep coordination records out of commits. Compare the report to the checkout. Identify conflicting edits, stale dependencies or missing evidence before resuming. Return disputed paths to the coordinator. Use the [writing workflow](../doc-writing/SKILL.md) for affected contracts.

After the documentation commit or recorded exemption and DOCUMENTED, the coordinator prepares the change. Adapt the level, goal and owning page in this example. For a documented exemption use `--reason "specific explanation"` in place of the document list.

```powershell
uv run --project tools/governance --locked python tools/governance/gov.py prepare --level L2 --goal G01 --docs docs/architecture.md
```

Check the exit status before advancing. Implement within the assigned paths. At each complete unit, report the exact paths and checks to the coordinator for [atomic commit](../commit-check/SKILL.md). Run the checks matched to the criteria and the relevant [build verification](../../../docs/development/build.md). For READY supply a single-line --outcome and --evidence covering the criteria and configuration. Record actual results, skipped checks and remaining risk. Give the [reviewer](../independent-review/SKILL.md) criterion IDs, changed paths and raw evidence. Follow the recovery instructions for failed or interrupted work.
