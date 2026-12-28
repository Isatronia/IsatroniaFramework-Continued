# Repository Guidelines

The key words “MUST”, “MUST NOT”, “REQUIRED”, “SHALL”, “SHALL NOT”, “SHOULD”, “SHOULD NOT”, “RECOMMENDED”, “MAY”, and “OPTIONAL” in documents or prompts are to be interpreted as described in `RFC 2119`.

## Start here

Follow [progressive disclosure](docs/guidelines/documentation.md). Use the [architecture map](docs/architecture.md) or [Chinese map](docs/architecture.zh.md) to locate the owning pages. Consult historical [Agent Notes](.agents/notes/README.md) when reconsidering a trade-off. Do not automatically load every note or skill.

## Working agreement

Apply the [change workflow](docs/development/workflow.md) before implementation. Start a new branch for each approved main plan. Keep its serial corrections on that branch. Keep master stable. For C++ edits follow the [repository coding style](docs/guidelines/cpp.md) and update it when rules change. Use the [build and test guide](docs/development/build.md) and the [governance CLI](docs/development/tools.md). Never claim unobserved coverage.

Follow the repository [commit protocol](docs/development/workflow.md#commit-protocol) over generic commit instructions. Within an approved task the coordinator MUST commit completed units without asking for per-message approval. Implementation approval does not authorize integration, push or release. At READY stop for independent review and explicit user approval of the candidate. Use the [integration workflow](.agents/skills/integration-check/SKILL.md) for dev.

The coordinator partitions [recoverable tasks](docs/development/tasks.md), reconciles shared changes and owns integration. Check ownership before editing. Do not overwrite someone else's changes. Allocate an ID for a formal proposal. Wait for explicit user approval before creating its implementation branch or assigning writes. Use stable Q01, T01 and AC01 identifiers within each goal. Check shared ownership in the current worktree and coordinate overlap warnings across worktrees. Ask unresolved design questions directly in chat. Silence is not approval.

## Skills by activity

- [Explore terminology and alternative problem definitions](.agents/skills/reframe/SKILL.md) only on explicit user request (`$reframe`).
- [Plan](.agents/skills/task-planning/SKILL.md) or [resume implementation](.agents/skills/task-execution/SKILL.md).
- [Write](.agents/skills/doc-writing/SKILL.md), [measure](.agents/skills/doc-count/SKILL.md) or [review documentation](.agents/skills/doc-review/SKILL.md).
- [Check C++](.agents/skills/cpp-style-instruction/SKILL.md), [review independently](.agents/skills/independent-review/SKILL.md) or [verify a commit](.agents/skills/commit-check/SKILL.md).
