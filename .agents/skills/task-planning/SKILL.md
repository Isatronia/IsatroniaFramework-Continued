---
name: task-planning
description: Scope a goal, choose a review level and divide work into recoverable assignments.
---
# Plan work

Apply [classification](../../../docs/development/workflow.md#classification) to the whole request. Trace the behavior from the [architecture entry](../../../docs/architecture.md). Resolve consequential choices with the user and record which observable outcomes establish success.

Use the [task commands](../../../docs/development/tasks.md) to create the required records. Adapt these prompts in their bodies and omit unused sections. Keep generated state in the tool.

## Goal template

- Outcome and exclusions. Who should observe what change?
- Acceptance. Give each criterion a stable ID, input, expected result and way to verify it.
- Decisions. Link the owner pages and identify unresolved questions that block progress.

## Child template

- Scope. Which criterion IDs does this work satisfy? Which dependency supplies its inputs?
- Handoff. Identify the output, a reproducible check and the evidence location.

Check assignments against the actual paths, including documents, sidecars and test fixtures. Hand off the goal ID, child IDs, ownership and unresolved dependencies to [task execution](../task-execution/SKILL.md).
