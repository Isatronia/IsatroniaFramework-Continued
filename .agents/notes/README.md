# Agent Notes

Capture a decision when its rationale or a deferred alternative would help a later contributor. Link to the [current contract](../../docs/architecture.md) and relevant evidence. Keep transient progress in [task records](../../docs/development/tasks.md) and use Git to recover past text.

## Lifecycle

Use `<state>/<topic>/yyyy-mm-dd-topic.md` with the original decision date. Create topic directories as needed. Move the same note when its state changes and repair incoming links.

- `proposed` holds an option awaiting a decision or implementation. Record the open question and the evidence needed to resolve it.
- `implemented` explains why an adopted approach was put into use. Link its owning document.
- `rejected` records a declined option and the reason it was ruled out.
- `archived` preserves a superseded or retired record. Freeze its content. Repair only links and necessary metadata. Open a new note for a new decision and link its predecessor.

## Topics

- [Rendering alternatives](proposed/architecture/2026-08-10-rendering-backends.md)
- [Documentation governance](implemented/process/2026-12-23-documentation-governance.md)
