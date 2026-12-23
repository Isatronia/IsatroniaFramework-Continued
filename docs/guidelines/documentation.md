# Documentation rules

English | [中文](documentation.zh.md)

## Progressive disclosure

Each fact has one owner. An English page and its Chinese translation count as one source. Explain the local responsibility and link directly to details. Read further as needed for the task, including cross-module effects. No cumulative reading limit applies. Split oversized pages by responsibility. Keep history in Git and durable rationale in Agent Notes. Do not repeat source inventories, temporary status, obsolete plans or reasoning transcripts.

## Page pairs

Every Markdown page under docs has an authoritative `name.md`, a `name.zh.md` and a `name.i18n.yaml`. From each root architecture entry in docs/, every page in that language must be reachable through relative Markdown links. Use exact path case and valid heading fragments. A language switch may link to the counterpart only. External links and source references do not create navigation edges.

Preserve heading order, levels, examples, reference targets and obligation strength. Review meaning, omissions, failure conditions and RFC 2119 keywords in context. Paragraphs may differ. Use identical fenced code. After bilingual review, explicitly seal only the reviewed pairs. Schema 1 stores source and translation filenames and separate full SHA-256 hashes over UTF-8 with CRLF converted to LF. A digest confirms content identity with the reviewed version. It cannot establish equivalence between languages.

## Length

Each project Markdown file including instructions, skills, notes and temporary tasks has a hard limit of 1500 units. Count each Han character, word and digit run. Include headings, table cells, link labels, inline code and natural-language metadata. Ignore markup, link destinations, fenced code and generated fields. Never hide prose in code. Store raw logs separately and link evidence.
