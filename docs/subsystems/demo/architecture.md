# Demo

English | [中文](architecture.zh.md)

## Runnable application

`IsatroniaDemoProject` builds as a `WIN32` application linking the `IsatroniaFrame` static library. It serves as the default Visual Studio startup project with `IsatroniaDemoProject/` as the debugger working directory. Art resource directories (`/rcs/` and `/IsatroniaDemoProject/rcs/`) are excluded from Git.

[WinMain](../../../IsatroniaDemoProject/Code/Main.cpp) uses the [platform's backend selection](../platform/architecture.md) to instantiate `DemoApp<D3D12App>`, `DemoApp<D2DApp>`, or `DemoApp<DDApp>` without silent fallback on initialization failure. It initializes the application and returns the result of its message loop. An exception escaping construction, initialization or the loop displays “Demo failed to start.” and returns 1.

[DemoApp](../../../IsatroniaDemoProject/Code/Windows/DemoApp.cpp) generates a 64 × 64 image of alternating blue squares in memory. Each square measures 8 × 8 pixels. Each update begins a frame, submits the tile in repeat mode across the client area, presents and ends the frame. An invalid or unloaded [image](../resource/architecture.md) skips submission while the rest of the frame still runs.

## Smoke test

Pass `--smoke-test` to enable [platform smoke mode](../platform/architecture.md). See [build verification](../../development/build.md) for automated `CTest` runs with `--backend=d3d12`, `--backend=d2d`, and `--backend=ddraw`, versus interactive runs without `--smoke-test` to inspect the pattern and check coverage after resizing.
