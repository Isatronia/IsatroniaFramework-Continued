---
name: doc-review
description: Review bilingual facts, references, ownership and translation fidelity without editing or sealing files.
---
# Review a pair

Read the [documentation rules](../../../docs/guidelines/documentation.md). Compare each changed English section with its Chinese counterpart and the relevant source or approved specification. Identify obligations, exceptions, units, defaults and example outcomes that changed in just one language.

Search for distinctive terms in other pages. Follow links in each language to confirm the reader reaches the intended fact. Flag paraphrased duplicates, filler, obsolete promises and examples that contradict the owner.

Run from the repository root.

```powershell
uv run --project tools/governance --locked python tools/governance/gov.py docs links
uv run --project tools/governance --locked python tools/governance/gov.py docs reachability
uv run --project tools/governance --locked python tools/governance/gov.py docs check
```

Report pair paths, evidence per discrepancy and command exit codes. Distinguish semantic agreement awaiting a new seal from mechanical success. Refer a reviewed pair to the [writer](../doc-writing/SKILL.md) to seal and check again. Never refresh a digest as part of review.
