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

Start a new local branch from dev for each plan. A hotfix may start at master. Review the [owning pages](../guidelines/documentation.md) before coding. When facts change, seal and commit the affected pairs separately before implementing them. Pause affected work for design changes and commit the revision first. Otherwise record the exemption reason. Follow the [CLI procedure](tools.md) to prepare the baseline.

The coordinator alone writes Git state. Commit each coherent, buildable change promptly, including a focused test, refactor, fix or documentation unit. Combine inseparable changes. Before switching objectives, inspect the staged diff and commit completed units. Stage explicit paths or hunks only. Track only files needed to build, run, maintain, understand or test the project. Keep generated output and local work records out of history. Use an imperative conventional subject under 72 characters. Synchronization merges may use the Git merge subject. No full-goal verification or per-message approval is required between these commits.

## Integration and release

Only the coordinator may integrate. Merge a newer dev into the topic branch without rewriting history, resolve conflicts, reconfirm the baseline and rerun affected checks. Review the entire change against dev at the applicable level. Verify the actual candidate with clean tracked files, all formal pages, changed agent documents, relevant builds and tests. Check ownership, atomicity and necessity. Supply actual verification results and any exemption in the merge message. Keep PR evidence and related issues linked where applicable.

At READY the implementer MUST report the baseline, final commit and evidence and stop, even when also coordinating the work. Keep the internal L2 review. Before integration at any level, an independent reviewer MUST check the full candidate against dev. After PASS, the coordinator MUST obtain explicit user approval to integrate this candidate. Implementation approval and CLI verification cannot grant this permission. If either commit changes, repeat the review and request fresh approval.

Once authorized, integrate locally into dev with a two-parent merge even when fast-forward is possible. Only then close the goal and remove its new local topic branch after checking reachability. Preserve pre-existing branches. No direct commits on dev or master. Only an explicit release request authorizes promotion from validated dev to master. Push only with explicit permission, only master and dev. Do not force-push or rewrite shared history.

A release cycle spans successful local releases. Integrate a [goal group](tasks.md) on its shared branch. Record each integrated goal's ID, title, outcome and verification including omissions in the dev merge. Only these goals require permanent traceability, for example v1.2.3/G01. Questions, child tasks, individual criteria and cancellations are temporary.

Block release until every goal is DONE or explicitly CANCELLED. On clean dev use the [release command](tools.md) to merge into master and create an annotated vMAJOR.MINOR.PATCH tag. Increment major for incompatible API changes, minor for compatible features and patch for compatible fixes. Restart at G01 only after both merge and tag succeed, including patch releases. Push, cleanup and failed releases never reset numbering.
