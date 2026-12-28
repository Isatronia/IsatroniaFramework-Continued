# Governance CLI

English | [中文](tools.zh.md)

Run from the repository root. Install uv, then use the locked environment. The examples use PowerShell.

```powershell
uv sync --project tools/governance --locked
function Invoke-Governance { uv run --project tools/governance --locked python tools/governance/gov.py @args }
Invoke-Governance docs count
Invoke-Governance docs links
Invoke-Governance docs reachability
Invoke-Governance i18n write docs/architecture.md --reviewed
Invoke-Governance docs check
Invoke-Governance install-hooks
```

## Inspection

Count reports current project Markdown. Links and reachability both validate the bilingual navigation graph. Use i18n check or docs check to include lengths and hashes. Supply English paths to write only after [review](../guidelines/documentation.md). Use --json before the command for machine output. Checks return a nonzero exit code on failure.

## Preparing integration

Install hooks explicitly per clone. Local checks are bypassable. Review level and translation quality require judgment. Follow the [workflow](workflow.md). Work on a local topic containing current dev. Prepare after the documentation commit with --level L0, L1 or L2. Include --goal G01 above L0. Use --docs with relevant English paths or omit to snapshot all formal pages. Include all changed pairs. Supply --reason when no formal fact changes. Prepare again after changing the specification or synchronizing a moving base. One active preparation per checkout.

After committing implementation units, run applicable tests. For recorded goals advance through review to READY. On the topic branch run verify. Only the coordinator may run integrate after [independent review and explicit user approval](workflow.md#integration-and-release). The command rechecks the candidate, records the supplied results and exemption, moves dev only if unchanged and switches to dev. For a new branch the coordinator supplies --delete-topic and its exact name to request automatic cleanup. Omit it for pre-existing branches. Verification checks generated paths throughout the merged history. For L1/L2 also pass --goal G01 to integrate. No network operation is performed.

```text
prepare --level L0 --reason "Correct a README typo"
verify
integrate --target dev --verification "Checked the corrected link"
```

## Hook verification

Run the suite from the root. It uses disposable repositories for commit tests. The hook integration test requires uv and its cached locked packages. A failed commit keeps the snapshot. If integration stops after dev advances, inspect both parents before task recovery. Never repeat a successful merge to fix cleanup.

```powershell
uv run --project tools/governance --locked python -m unittest discover -s tools/governance/tests
git config --local --get core.hooksPath
```

## Local release

Use the latest effective goal for group preparation and integration. For an explicitly authorized [release](workflow.md), leave master unchecked out in all worktrees. Run the following on validated dev with the actual next version and results. Inspect refs before retrying an interrupted release with the same tag. No push occurs.

```text
release --tag v1.2.3 --verification "Release checks passed"
```
