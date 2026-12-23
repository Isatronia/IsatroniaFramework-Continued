# Change review and commits

English | [中文](workflow.zh.md)

## Classification

Classify the whole change before splitting it. Escalate immediately when risk increases. Confirm the goal and material design choices with the user. Ask again before changing scope, weakening acceptance or performing an irreversible action.

- L2 requires an independent reviewer and task records for multiple implementers, observable behavior changes (including fixes), API, format, configuration, architecture, dependency, ownership, lifetime, concurrency, rendering, input, physics, build, hook or governance changes. Removing tests, weakening assertions, missing verification or uncertainty also trigger L2.
- L1 permits self-review for one implementer making reproducibly verifiable internal changes within one module, preserving contracts and triggering no L2 condition. Keep one task record.
- L0 permits self-review without a task file for a single author's mechanically checkable, nonsemantic maintenance such as spelling, links or a local rename. No asset presentation or acceptance change qualifies.

## Review

Inspect goals, criteria, authoritative rules, actual diff and raw evidence independently. At L2, a reviewer who edited the change cannot approve it. Report location, trigger and impact. P0 covers destructive or critical faults, P1 broken contracts and crashes, P2 reproducible defects or important test gaps. Any of these requires CHANGES_REQUIRED. P3 is optional. Missing evidence means BLOCKED. Only PASS permits submission. Recheck changed evidence and integration. Never count an unperformed check as passing.

## Commit protocol

Start a branch per plan. Review and update the relevant [documents](../guidelines/documentation.md) before coding. Seal reviewed pairs. Record a reason if no formal fact changes. Prepare a local snapshot of HEAD and relevant files. Reconfirm after either changes. Implement, test, review and stage only the accepted unit. Verify the index, including all formal pages and changed Agent Markdown. Keep PNG and VSDX files local.

Use an imperative conventional subject under 72 characters. Include a Verification line with actual results and a Docs-Impact line with the exemption reason when applicable. Commit each accepted stage together with its documentation. Clean only after the final matching commit. Merge after full testing and authorization. In PRs link the issue, explain scope and record configurations. Share visual evidence outside Git for rendering changes.
