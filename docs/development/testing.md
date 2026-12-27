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
