# Demo

English | [中文](architecture.zh.md)

## Runnable application

`IsatroniaDemoProject` builds as a `WIN32` application linking the `IsatroniaFrame` static library. It serves as the default Visual Studio startup project with `IsatroniaDemoProject/` as the debugger working directory.

[WinMain](../../../IsatroniaDemoProject/Code/Main.cpp) applies [platform selection](../platform/architecture.md), injects the selected backend into one `DemoApp` derived from `App`, initializes it and returns its loop result. [DemoApp](../../../IsatroniaDemoProject/Code/Windows/DemoApp.cpp) draws and requests readback through [IRenderingContext](../rendering/architecture.md) without backend template parameters, type checks or downcasts.

The demo generates a 64 × 64 image of alternating blue 8 × 8 squares in memory. Each update submits it in `Repeat` mode across the client area. If the [tile](../resource/architecture.md) is invalid or unloaded, skip that submission and continue the frame. Run without `--smoke-test` to check resize coverage and input interactively. In interactive mode, only `WinMain` displays “Demo failed to start.” once for a startup or loop exception and returns 1.

## Smoke test

Run `--smoke-test` with each of `--backend=d3d12` and `--backend=ddraw`. Supply the [required assets](../../development/build.md) under `--asset-root=<directory>`. If omitted, use the working directory when it contains `rcs/`, otherwise its parent. The asset root locates direct inputs only. [Relative paths](../sprite/architecture.md) inside the configuration still resolve from the working directory. Missing or invalid inputs fail with the offending path. On any smoke failure, including window or backend initialization failure, `WinMain` writes a diagnostic and returns 1 without showing a dialog or waiting for input.

Draw the real sprite's `idle` frame at (16, 16) over the tiles. Check the [readback request result](../rendering/architecture.md#optional-readback) for this attempt. Every presented frame must report success after `endFrame`.

- `Accepted` requires a capture with a matching frame index. The selected opaque sprite pixel must lie within the image and differ from both tile colors. A missing capture or failed check fails the smoke test.
- Only `Unsupported` permits skipping the pixel check. Report that only presentation status was checked for output.
- `Unavailable` fails the smoke test. Report the unavailable context.

A successful presentation cannot prove that the sprite was drawn. Excluding the tile colors cannot identify a wrong texture. Record these limits when reporting [System coverage](../../development/testing.md).
