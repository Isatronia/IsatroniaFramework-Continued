# Recoverable work

English | [中文](tasks.zh.md)

Run [governance](tools.md) task from the repository root. L0 needs no record. Under the Git common directory, governance/work/G01/current.md holds the L1 goal. L2 adds tasks/T01.md per child. All worktrees share these paths. Read YAML state, ownership, revision, evidence and history before editing prose. Keep records short and paths stable. Stop concurrent writers before editing. Check legacy .agents/work records during migration.

## Create and assign

Clarify requirements before allocating a Goal. Discussion questions are provisional. A formal proposal reserves its number immediately in PROPOSED. Number main goals upwards from G01 within the [release cycle](workflow.md). Never reuse an allocated number in that cycle. Task T01, Question Q01 and Acceptance Criterion AC01 each start afresh per goal. Use stable uppercase prefixes and positive decimal numbers padded to at least two digits without extra zeros or separators. Qualify references like G01/T01. Put specific constraints in optional Constraints, link standing rules and keep durable decisions in Agent Notes.

```text
propose AUTO --level L2 --title "Sprite loading" --criteria "AC01 reject malformed input"
add G01 T01 --title "Check bounds" --criteria AC01
revise G01 --criteria "AC01 reject invalid bounds" --reason "Clarify input"
status G01
```

Propose from any worktree. Add only unassigned children. For unbound proposals, revise accepts a title, criteria, --level and --questions. Give a reason and retain all existing AC and Q identifiers. L1 cannot have children. Proposals reserve no branch or files and cannot enter implementation. Cancel with transition G01 CANCELLED --reason withdrawn. Open proposals block release.

After explicit user approval, create and switch to a clean topic at the current dev tip, then bind it as below. Supply --writes at approval for L1. For an already approved plan without an ID use create AUTO --approved directly. Legacy proposals keep their branch and also require --approved. Both paths record user approval. PROPOSED can only move to APPROVED or CANCELLED, never BLOCKED.

```text
transition G01 APPROVED --approved
assign G01 T01 --owner parser --writes src/parser.cpp
status G01
```

The coordinator assigns exact paths including both ends of renames, using --writes at direct creation for L1. Use --depends T01 for prerequisites. One active writer per path per worktree. Overlap elsewhere warns. Stop an owner before reassignment. Only the owner advances a child via --actor. Identities and approvals are declarations. Updates serialize and optional --revision rejects stale writes.

## Advance

Commit the bilingual contract or confirm exemption before DOCUMENTED. Run prepare before IMPLEMENTING. Commit coherent units independently. Children start PENDING or ASSIGNED. Wait for verified dependencies. Return failed reviews to IN_PROGRESS. Record actual checks, criteria, configuration, results, limitations and relevant log paths against the reviewed snapshot.

```text
transition G01 DOCUMENTED
transition G01 IMPLEMENTING
transition G01 IN_PROGRESS --task T01 --actor parser
transition G01 IN_REVIEW --task T01 --actor parser
transition G01 VERIFIED --task T01 --actor parser --evidence "AC01 malformed fixture passed" --reviewer audit
transition G01 REVIEWING
transition G01 VERIFYING --reviewer audit
transition G01 READY --outcome "Reject truncated sprites" --evidence "AC01 Debug fixture passed"
create G01+ --inherit --level L2 --title "Fix bounds" --criteria "AC01 reject empty input"
```

Enter REVIEWING with clean tracked files and index after all children are verified or explicitly cancelled by the user. Review the committed changes and ownership. READY preserves that goal's acceptance and releases write ownership. Before integration use independent corrective goals for external findings or requirement deviations. Share the branch. Allocate A through Z in order, one at a time, after the previous reaches READY or is cancelled. Stop and replan at exhaustion. Inherit approval only within scope. Changed requirements or design need renewed approval via --approved. New scope needs a new main goal.

All remaining goals must be READY. Verify the entire final branch, including regression checks. Only the matching dev merge closes them together as DONE. Use a fresh branch from dev after DONE.

## Recover

Use resume G01 to inspect HEAD, changes, assignments and stale evidence. Investigate unknown edits. Stop the former writer before assign G01 T01 --owner replacement --writes src/parser.cpp. BLOCKED needs --reason and returns to the prior state. CANCELLED requires user authorization and reason. Resolve outstanding edits and findings before skipping a cancelled correction. Invalidate stale children with INVALIDATED then restart. If dev moves, merge dev into the topic, reconcile changes, run rebase G01 --reason "reviewed external changes" and renew affected checks. This updates the baseline without rewriting Git history.

After interrupted integration use finish G01 only for the merge with baseline and reviewed tip as ordered parents and the reviewed tree. Preserve required history before cleaning temporary records. Inspect unexpected files separately.
