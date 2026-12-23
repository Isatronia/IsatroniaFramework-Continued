---
name: doc-writing
description: Use when adding, moving or correcting a project document before implementation.
---
# Write a change

1. Start at the [architecture entry](../../../docs/architecture.md). Locate the owner by following the affected behavior. Search related pages and source for the same claim.
2. Apply the [documentation rules](../../../docs/guidelines/documentation.md). Write the English contract first. Identify the actor, input, result and exceptions that affect callers. Replace copies with links and adjust inbound links when moving a fact.
3. Update the Chinese counterpart. Compare a successful example and a failure case in both languages. Check [length](../doc-count/SKILL.md) and request a [pair review](../doc-review/SKILL.md).
4. After review, substitute the reviewed English path below. Inspect the resulting diff. If either text changes, review the pair again.

```powershell
uv run --project tools/governance --locked python tools/governance/gov.py i18n write docs/architecture.md --reviewed
uv run --project tools/governance --locked python tools/governance/gov.py docs check
```

Return the owner paths, references changed, review result and check output. Keep decision rationale in [Agent Notes](../../notes/README.md).
