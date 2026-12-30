# Build and verify

English | [中文](build.zh.md)

Use CMake 4.2+ (`CMakeLists.txt` and `CMakePresets.json`) with the Visual Studio 2026 generator (`Visual Studio 18 2026`, introduced in CMake 4.2), an MSVC C++20 toolset, and the Windows 10 SDK from the repository root. The `vs2026-x64` and `vs2026-win32` presets use the generator's default MSVC toolset (`v145`) without hardcoding a toolset version.

## Presets and outputs

Each build tree under `out/<preset>/` contains `lib/<Config>/IsatroniaFrame.lib` and `bin/<Config>/IsatroniaDemoProject.exe`. `IsatroniaFrame` links `d3d12`, `dxgi`, and `d3dcompiler` alongside DirectDraw (`ddraw`, `dxguid`) and `user32` publicly, and links `gdi32`, `ole32`, and `windowscodecs` privately (no longer linking `d2d1` or `dwrite`).

Three workflow presets cover each architecture: `*-debug` builds `Debug`, `*-release` builds `Release` (with whole-program optimization `/GL` and `/LTCG`, `/Gy`, `/Oi`, `/OPT:REF`, `/OPT:ICF`), and `*-test` reuses `Release` and runs `CTest`.

System tests use two working directories. At the repository root, supply `rcs/chara/chara.ase` alongside the tracked `rcs/sprites/charaSprite.ifsprite`. Copy both files into `IsatroniaDemoProject/` with the same relative paths and refresh the copies when either changes. Git ignores the ASE and the Demo copies. The [sprite loader](../subsystems/sprite/architecture.md) resolves the nested ASE path from the working directory. Unit and Integration tests require no external assets.

```powershell
cmake --workflow --preset vs2026-x64-debug
ctest --preset vs2026-x64-debug
cmake --workflow --preset vs2026-x64-release
cmake --workflow --preset vs2026-x64-test
```

Use `vs2026-win32` presets for 32-bit builds. Check each exit code. Keep the presets' empty-selection failure policy. Add focused regression tests for behavior changes.

## Test migration acceptance

Check both architectures against the [testing contract](testing.md). The four legacy programs and two Demo launches register six entries without level labels. Preserve the timeout baseline of 60 seconds for the backend suite and 30 seconds elsewhere, checking individual limits when splitting.

With tests enabled, pin and hash-check GoogleTest via FetchContent. Link it only to test targets. Allow network access on first configuration and disable GMock. In a fresh tree verify that the disabled path below builds the engine and demo without fetching GoogleTest. The selection examples require migrated x64 Release tests to be built first.

```powershell
cmake --preset vs2026-x64 -B out/no-tests -DBUILD_TESTING=OFF
cmake --build out/no-tests --config Release
ctest --preset vs2026-x64-test --show-only=json-v1
ctest --preset vs2026-x64-test -L "^Unit$" -L "^Framework$"
ctest --preset vs2026-x64-test -L "^System$"
```

## Manual check

Visual Studio sets `IsatroniaDemoProject` as the default `F5` startup project with `IsatroniaDemoProject/` as the working directory. You can also run `.\out\vs2026-x64\bin\Debug\IsatroniaDemoProject.exe` directly without `--smoke-test`. Inspect checkerboard drawing, resize coverage, keyboard input (`F2` to toggle pause, `Escape` to exit), focus activation and deactivation, and shutdown. Record observed results and untested items. Keep `out/` and `CMakeUserPresets.json` out of Git.
