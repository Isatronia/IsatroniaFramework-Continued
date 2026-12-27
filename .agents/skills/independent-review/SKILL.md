---
name: independent-review
description: Independently review a child or committed integration candidate, including evidence quality and slop checks.
---
# Review without editing

Check reviewer eligibility and use the [review policy](../../../docs/development/workflow.md#review) to rate findings. Obtain the acceptance criteria, owner pages, current revision, assignments and raw results. Inspect the actual changes before reading the author's conclusions.

```powershell
git status --short
git log --oneline dev..HEAD
git diff --check dev HEAD
git diff dev HEAD
```

Inspect relevant untracked files separately. For a goal group compare each correction with its own starting commit and review the combined change from dev for regressions. Trace each acceptance case through the implementation. Reproduce risky failures and confirm the recorded tests exercise the changed path. Check [C++ style](../cpp-style-instruction/SKILL.md) or [document pairs](../doc-review/SKILL.md) as applicable.

## Slop check

For each added block, identify the requirement or regression it addresses. Look for unused wrappers, speculative fallback paths, unrelated refactors, duplicated rules and comments that merely narrate code. Compare test assertions to the expected output. Flag swallowed errors, checks that cannot fail, weakened assertions and generated claims with no evidence. Explain the concrete cost or failure before assigning severity.

## Report

Give the review scope and revision, verdict, findings by severity, path and line, trigger, impact, evidence and required verification. Include untested criteria and residual risks. Return findings to the writer. Recheck corrected changes against the final committed tip.
