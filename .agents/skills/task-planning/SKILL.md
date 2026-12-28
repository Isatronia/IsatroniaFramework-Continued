---
name: task-planning
description: Scope a goal, choose a review level and divide work into recoverable assignments.
---
# Plan work

Apply [classification](../../../docs/development/workflow.md#classification) to the whole request. Trace the behavior from the [architecture entry](../../../docs/architecture.md). Resolve consequential choices with the user and record which observable outcomes establish success.

Keep exploration in chat. Persist a requested formal plan with propose AUTO. Share its ID and path for review. Use revise with a reason for changes. After explicit approval create a fresh branch from dev and run transition G01 APPROVED --approved with the actual ID. Use create AUTO --approved only for approved plans without an ID. Use create G01+ --inherit only for a correction within the approved scope after READY. Obtain fresh approval for changed requirements or design. Use the [task commands](../../../docs/development/tasks.md) to create the required records. Adapt these prompts in their bodies and omit unused sections. Keep generated state in the tool.

## Goal template

- Outcome and exclusions. Who should observe what change?
- Acceptance. Give each criterion a stable ID, input, expected result and way to verify it.
- Questions. Carry relevant discussion into goal-local Q01 references. Keep enduring rationale in Agent Notes.
- Constraints (optional). Describe goal-specific limits and link existing contracts.

## Child template

- Scope. Which criterion IDs does this work satisfy? Which dependency supplies its inputs?
- Handoff. Identify the output, a reproducible check and the evidence location.

Check assignments against the actual paths, including documents, sidecars and test fixtures. Hand off the goal ID, child IDs, ownership and unresolved dependencies to [task execution](../task-execution/SKILL.md).
