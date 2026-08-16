# Repository Guidelines

## Project Structure & Module Organization

- `IsatroniaFrame.sln` is the Visual Studio 2022 solution. It targets C++20, Windows SDK 10.0, and Win32/x64.
- `IsatroniaFrame/` contains the engine and its local demo:
  - `Isatronia/` holds framework modules: `Framework`, `Platform`, `Rendering`, `Resource`, `Physics`, `Sprite`, `I18n`, and `Exceptions`.
  - `Demo/` contains engine-local demo code.
- `IsatroniaDemoProject/Code/` contains the runnable demo application.
- `libs/` holds support code, `rcs/` holds assets, and `Document/` holds design, roadmap, and style documents.
- Build output goes under project `x64/<Configuration>/`. Do not commit generated binaries or intermediate files.

## Build, Test, and Development Commands

From the repository root in a Visual Studio developer shell:

```powershell
msbuild IsatroniaFrame.sln /m /p:Configuration=Debug /p:Platform=x64
msbuild IsatroniaFrame.sln /m /p:Configuration=Release /p:Platform=x64
```

Use `x64` when running on the target RTX 2070 development machine. After a Debug build, run the demo with:

```powershell
.\IsatroniaDemoProject\x64\Debug\IsatroniaDemoProject.exe
```

`Test|x64` is a reserved build configuration; it is not currently an automated test runner.

Always checkout for a new branch when implementing a new plan to keep master branch clean and stable while merge that to master after fully tested.

## Coding Style & Naming Conventions

Follow `Document/code-style.md` and update that document when coding rules change.

- Use Hungarian Notation: `m` for members, `m_` for private members, `g_` for globals, and `C` for class names unless an existing `I*` or `IF*` interface/framework exception applies.
- Function names have no leading letter and use the project's established casing.
- Always declare `public`, `private`, and `protected` explicitly when the corresponding section exists.
- Never use `auto` for a variable definition, except for lambdas, structured bindings, obvious range-for types, or names longer than 20 letters.
- Prefer the constant on the left in comparisons, for example `if (NULL == var)`.
- Use module namespaces and avoid `using namespace`.
- Keep source UTF-8; the `.editorconfig` file applies to `.cs`, `.cpp`, and `.h` files.

## Testing Guidelines

There is currently no automated test project or test framework. Build and run the demo as a smoke test, and manually verify rendering, input, and lifecycle behavior. When adding testable modules, add focused unit tests and keep test names descriptive of the behavior being verified. Do not claim test coverage that is not present.

## Commit & Pull Request Guidelines

Recent history favors short, imperative commit subjects, with conventional prefixes such as `feat:`, `fix:`, `refactor:`, `style:`, and `docs:`. Keep subjects under 72 characters and explain the reason for the change in the body when it is not obvious.

Pull requests should describe the change, link any related issue, list the configuration used to verify it, and include screenshots for visual or rendering changes. Keep PRs scoped, avoid unrelated refactors, and update `Document/` when architecture, behavior, or coding conventions change.

Remember to update `Document/系统模块结构与职责说明.md` before commit changes.
