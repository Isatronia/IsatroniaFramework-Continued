---
name: doc-count
description: Measure repository Markdown and identify where oversized pages should split.
---
# Measure documentation

Read the [length rule](../../../docs/guidelines/documentation.md#length). Run from the repository root.

```powershell
uv run --project tools/governance --locked python tools/governance/gov.py docs count
```

Report the exit code and the measured units for each affected file. For each overrun, identify an independent responsibility by heading and recommend a destination. Keep the current entry linked to the extracted content. For formal pairs, check both translations after a split and return them for [review](../doc-review/SKILL.md).
