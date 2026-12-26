# Recoverable work

English | [中文](tasks.zh.md)

Use `uv run --project tools/governance python tools/governance/gov.py task` followed by a command below, from the repository root. L0 needs no task. L1 keeps a single `.agents/work/G01/current.md`. L2 adds one Markdown file per child in `tasks/`. Keep the same path across states so links survive. YAML front matter owns state, assignments, revision, evidence and short transition history. The body describes the objective or the child's scope. Link longer criteria, questions and raw logs by stable IDs. Read current state and relevant children first.

## Create and assign

```text
create G01 --level L2 --title "Sprite loading" --criteria "AC-01 decode malformed input safely"
add G01 T01 --title "Check bounds" --owner parser --writes src/parser.cpp --criteria AC-01
status G01
```

The coordinator creates goals, assigns exact repository paths and advances goals. Add `--depends T01` for prerequisites. List every changed path including both ends of a rename. L1 supplies `--writes` at creation. One active writer per path, including across goals. Stop the previous writer before reassignment. Owners advance only their own child using `--actor`. Identities are declarations, not authentication. The tool serializes updates and rejects stale optional `--revision` values. Edit prose only when no writer is updating that record. Keep each file within its document budget.

## Advance

```text
transition G01 APPROVED
transition G01 DOCUMENTED
transition G01 IMPLEMENTING
transition G01 IN_PROGRESS --task T01 --actor parser
transition G01 IN_REVIEW --task T01 --actor parser
transition G01 VERIFIED --task T01 --actor parser --evidence "AC-01 passed malformed fixture" --reviewer audit
transition G01 REVIEWING
transition G01 VERIFYING --reviewer audit
transition G01 READY --evidence "AC-01 passed integrated tests"
```

Creation records the feature branch and dev baseline commit. Start in PROPOSED. Obtain user approval before APPROVED. Commit the bilingual specification or confirm an exemption under the [workflow](workflow.md) before DOCUMENTED. Run the [preparation check](tools.md) before IMPLEMENTING. The coordinator commits independent units without advancing task state.

Children start PENDING without an owner or ASSIGNED with one. Start only after dependencies pass. Return failed reviews to IN_PROGRESS. Supply evidence only for actual passes.

Enter REVIEWING only after all children are verified or explicitly cancelled with user approval. Keep the index and tracked files aligned with HEAD. Review the complete diff and path ownership from the baseline to the feature tip. Review binds that commit. Later commits require fresh review. DONE requires integration into dev. Manual recovery uses `finish G01` and requires the dev merge to have exactly the baseline and reviewed commit as parents, in that order, and the same tree as the reviewed commit.

## Recover

After stopping an interrupted owner use `assign G01 T01 --owner replacement --writes src/parser.cpp` and continue as the replacement.

Use `resume G01` to inspect HEAD, working changes, assignments, snapshot and stale evidence. Reconfirm owners and investigate unknown edits before continuing. Use BLOCKED with `--reason` and return to the recorded state when resolved. Use CANCELLED with a reason only on user cancellation. Return a failed integration to IMPLEMENTING or a changed specification to DOCUMENTED. Mark a stale child INVALIDATED, then restart it. If dev moves, merge dev into the feature branch, resolve conflicts and run `rebase G01 --reason "reviewed external changes"`. This task command resets the baseline and invalidates old verification without rewriting Git history. Recheck acceptance with the user if criteria changed.

Use `clean G01` only after DONE. Preserve durable decisions and commit verification summaries first. This removes only the completed goal's known temporary records. Inspect additional files separately.
