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

## Preparing a commit

Follow the [workflow](workflow.md). Prepare with --level L0, L1 or L2. Include --goal G01 above L0. Use --docs followed by relevant English paths or omit to snapshot all formal pages. Include all changed pairs. With no formal change give --reason and repeat that text on the Docs-Impact line. Stage the accepted files and run verify. One active preparation per checkout. Repeat preparation after a baseline change.

```text
prepare --level L0 --reason "Correct a README typo"
verify
```

Install hooks explicitly in each clone. The local hooks check the index and message, then finalize the matching goal. A local bypass remains possible. Review level and translation quality require human or agent judgment.

## Hook verification

Run the suite from the root. It uses disposable repositories for commit tests. The hook integration test requires uv and its cached locked packages. A failed commit keeps the snapshot. If the commit succeeds but its post-commit check fails, inspect HEAD before using task recovery. Never repeat a successful commit to fix cleanup.

```powershell
uv run --project tools/governance --locked python -m unittest discover -s tools/governance/tests
git config --local --get core.hooksPath
```
