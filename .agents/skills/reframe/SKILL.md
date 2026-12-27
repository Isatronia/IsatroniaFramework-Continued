---
name: reframe
description: "Use only when the user explicitly requests $reframe. Explore possible problem definitions, teach relevant terminology and draft a clearer request in chat."
---

# Explore a request

Run only on explicit user request. Other skills may suggest this optional step. Ambiguity alone never triggers it. Keep the exploration read-only and in chat. Do not write files, change task state or start implementation.

## Ground the discussion

Start with the user's original words and constraints. Inspect the relevant [owner pages](../../../docs/architecture.md) and source directly. Separate these kinds of evidence in the answer.

- **Repository facts** cite the paths that establish current behavior. Flag gaps or contradictions.
- **External references** link to primary documentation, source or papers. Open every citation and verify that it uses the term in the claimed sense. Drop unverified citations and disclose gaps in verification.
- **Hypotheses** identify assumptions, competing interpretations and the observation that would distinguish them. Explain which interpretation seems most likely and why it remains tentative.

## Teach only what changes a decision

Rank terms by their impact on the request. In plain language, explain which phrase each term clarifies and what concrete question it lets the user ask. Skip terms that resolve no ambiguity, expose no risk and affect no choice. Use no minimum counts.

Where useful, draw on neighboring fields. Explain what transfers and where the analogy breaks. Compare each candidate with keeping the current behavior. Identify the local problem, maintenance cost and any overlooked risks. Treat new capabilities as optional suggestions.

## Return a draft

End with a clearly labeled, unapproved rewrite that preserves the original intent, exclusions and constraints. Keep speculative additions separate. Surface unresolved choices directly in chat for the user or a subsequent grilling discussion. Only user-confirmed decisions may feed [task planning](../task-planning/SKILL.md). The draft grants no approval to change scope, acceptance criteria or implementation.
