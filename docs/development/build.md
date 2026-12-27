# Build and verify

English | [中文](build.zh.md)

Use CMake 4.2+ (`CMakeLists.txt` and `CMakePresets.json`) with the Visual Studio 2026 generator (`Visual Studio 18 2026`, introduced in CMake 4.2), an MSVC C++20 toolset, and the Windows 10 SDK from the repository root. The `vs2026-x64` and `vs2026-win32` presets use the generator's default MSVC toolset (`v145`) without hardcoding a toolset version.

## Presets and outputs

Each configure preset writes its build tree under `out/<preset>/`, producing `lib/<Config>/IsatroniaFrame.lib`, `bin/<Config>/IsatroniaDemoProject.exe`, `bin/<Config>/IsatroniaFrameTests.exe`, `bin/<Config>/IsatroniaTimingTests.exe`, `bin/<Config>/IsatroniaBackendTests.exe`, and `bin/<Config>/IsatroniaWicTests.exe`. `IsatroniaFrame` links `d3d12`, `dxgi`, and `d3dcompiler` alongside DirectDraw (`ddraw`, `dxguid`) and `user32` publicly, and links `gdi32`, `ole32`, and `windowscodecs` privately (no longer linking `d2d1` or `dwrite`).

Three workflow presets cover each architecture: `*-debug` builds `Debug`, `*-release` builds `Release` (with whole-program optimization `/GL` and `/LTCG`, `/Gy`, `/Oi`, `/OPT:REF`, `/OPT:ICF`), and `*-test` reuses `Release` and runs `CTest`.

Art resource directories (`/rcs/` and `/IsatroniaDemoProject/rcs/`) are ignored by Git, so place `rcs/chara/chara.ase` and `rcs/sprites/charaSprite.ifsprite` under the repository root locally before running tests, or test runs fail and block verification.

```powershell
cmake --workflow --preset vs2026-x64-debug
ctest --preset vs2026-x64-debug
cmake --workflow --preset vs2026-x64-release
cmake --workflow --preset vs2026-x64-test
```

Substitute `vs2026-win32` presets for 32-bit builds. Check exit codes after each command. `CTest` registers 6 tests: the [console tests](../../test/AseLoaderTests.cpp) (`IsatroniaFrameTests`), `IsatroniaTimingTests`, `IsatroniaBackendTests`, `IsatroniaWicTests` (self-contained temporary fixtures with no `/rcs/` dependency), and two [demo](../subsystems/demo/architecture.md) `--smoke-test` runs (`IsatroniaDemoSmokeD3D12` with `--backend=d3d12` and `IsatroniaDemoSmokeDDraw` with `--backend=ddraw`). `IsatroniaBackendTests` enforces `TIMEOUT 60`, while the other 5 tests (`IsatroniaFrameTests`, `IsatroniaTimingTests`, `IsatroniaWicTests`, `IsatroniaDemoSmokeD3D12`, `IsatroniaDemoSmokeDDraw`) enforce `TIMEOUT 30`. Presets require discovered tests via `--no-tests=error` (`noTestsAction: "error"`). Add focused regression cases for changed behavior.

## Manual check

Visual Studio sets `IsatroniaDemoProject` as the default `F5` startup project with `IsatroniaDemoProject/` as the working directory. You can also run `.\out\vs2026-x64\bin\Debug\IsatroniaDemoProject.exe` directly without `--smoke-test`. Inspect checkerboard drawing, resize coverage, keyboard input (`F2` to toggle pause, `Escape` to exit), focus activation and deactivation, and shutdown. Record observed results and untested items. Keep `out/` and `CMakeUserPresets.json` out of Git.
