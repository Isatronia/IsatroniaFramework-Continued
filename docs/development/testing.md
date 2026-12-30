# Testing contract

English | [中文](testing.zh.md)

Use the [build guide](build.md) for commands. The [migration table](test-migration.md) distinguishes the original suites from required behavior. Until migration passes, verify registration before relying on a filter.

## Ownership and levels

Place tests under `test/<Module>/<Level>/` with the module that owns the contract. Build one executable per populated pair. A System entry may launch the [demo](../subsystems/demo/architecture.md) directly. Create directories only as needed.

| Level | Boundary | Required isolation |
|---|---|---|
| Unit | One logical behavior | No window, GPU or external fixture files |
| Integration | Collaboration across components | Generate fixtures locally. Declare filesystem, device and window requirements |
| System | Application startup through exit | Exercise the real assets on both D3D12 and DDraw |

Run Unit and Integration without either ignored asset directory. Integration may require a real device. System MUST load the [required inputs](build.md), render their content and exit successfully on each backend. Fail with the offending path on missing or invalid input. A checkerboard frame alone cannot establish asset coverage. Keep interactive behavior unchanged.

## Authoring

Prefer native GoogleTest suites, fixtures and assertions. Name suites and cases with descriptive ASCII letters and digits, starting with a letter. Put reusable domain helpers in `test/Support/`. Keep device setup out of logic helpers. Isolate temporary files, reset managers and release resources even after a fatal assertion. Tests MUST run independently of order and prior process state.

## Identity and discovery

Use `Module.Suite.Case` for one behavior. Level is metadata. A parameter instance appends a unique semantic suffix such as `/BlackBackground`, never a position or formatted parameter dump. Reject duplicate identities, including across levels. For example, `Framework.Timer.InitialState` identifies one behavior even if its source file moves within Framework.

Expose machine-readable registration metadata joined to CTest discovery. Each executable instance MUST resolve to one ID, module, level, suite, case, optional instance, target, attributes, exact CTest name and native GoogleTest filter when applicable. Preserve backend and environment attributes. Use the module and level as separate CTest labels. A direct demo entry has an executable, arguments and working directory instead of a GoogleTest filter.

## Execution and evidence

Register each runnable case or parameter instance separately with CTest. For a batch in one executable, filter the same instances in one GoogleTest process and report each result. Do not register the batch again as a duplicate test. Compare the selected and executed names and outcomes against isolated runs. An empty selection, omitted instance, skip or failed process cannot establish a pass.

For [task verification](tasks.md), record the snapshot, preset, configuration, selection, command, results, limitations and log paths. Run affected tests during development. Concentrate System checks at goal acceptance and repeat them earlier when the application path changes.

## Memory verification

For [object lifetime](../subsystems/memory/architecture.md), compare pure transitions with an independent owner model. Search one slot, two slots in one manager and one slot in each of two managers. Replay reachable operations on restricted real storage. Check production limits separately. Use controlled schedules and an isolated process for destruction violations. Verify App exit with ordinary objects before running both backend smoke tests.

## Rendering verification

For the [rendering contract](../subsystems/rendering/architecture.md), use a controllable clock and a test backend in `test/Support/` for Rendering Unit tests. Check batch boundaries under concurrent submission, early and deferred failures, recovery and single-use readback. Observe the batches, results and subsequent frames without inspecting private queues.

Keep common tests, D3D12 and DDraw separately selectable in CTest and GoogleTest. For a backend-local change run its affected Integration cases with synthetic inputs. For shared changes run the common tests and both backends, including device-specific cases. Repeat both System launches when application wiring changes.

For performance comparisons, record baseline and candidate revisions. Fix the device, architecture, build configuration, resolution, target frame rate, workload, warm-up and sampling window. Repeat the baseline and agree on tolerances from observed variation before implementation. Measure with readback off and separately with it on where supported. Compare CPU frame processing time, presentation call duration, frame interval distributions including P95 and P99, and pacing overruns. Investigate reproducible regressions, extra command copies and waits. Retain raw samples and identify unmeasured cases.

## Resource lifetime checks

For [resource migration](../subsystems/resource/migration.md), compare all live identities, strong counts and pending actions at synchronized checkpoints without retaining extra handles. Record reservation, publication, rollback and final destruction separately. Reopen failed files exclusively and retry with valid data. A clean final snapshot alone cannot prove that WIC decoded before allocation.

Submit a real sprite frame and release every caller handle before consumption. Check queue ownership, both backends’ frame-indexed pixels and final release. On discard verify release and absence of replay. Test timed replacement with a controlled clock and preserve the original clock on failure. Keep Physics regression and both [System working directories](build.md) in the run.
