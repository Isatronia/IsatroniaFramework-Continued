# Windows platform

English | [中文](architecture.zh.md)

## Window and message loop

[App.cpp](../../../IsatroniaFrame/Isatronia/Platform/App.cpp) registers the window class and forwards Win32 messages through `AppMainWndProc` to the current `App`. Window initialization failure raises `std::runtime_error`.

`FramePacer` (`IsatroniaFrame/Isatronia/Platform/FramePacer.h`) separates frame scheduling from elapsed timing (`Timer`). Applications configure the target frame rate with `App::setFrameRate(unsigned __int32)` and query it with `App::getFrameRate()` returning `unsigned __int32` (default 60 FPS, not fixed to 60 Hz). `App::setFrameRate(unsigned __int32)` and `FramePacer` reject zero and any value exceeding the clock's expressible ticks per second (`FramePacer::maxTargetFrameRate()`, e.g., `1,000,000,000` Hz on a nanosecond `steady_clock`) by throwing `std::invalid_argument`. `App::getFramePacer` exposes read-only pacer state.

Software pacing computes exact rational deadlines anchored to an epoch without promising physical display refresh accuracy. Overruns use **Skip Missed Frames** semantics: on overrun, `FramePacer` preserves the original epoch and computes in $O(1)$ the next deadline strictly later than the current time, consuming at most one frame without catch-up bursts and without changing scheduling phase. `overrunCount()` counts overrun events, not skipped frames. `resume()`, `reset()`, and `setTargetFrameRate()` each re-anchor independently.

`run` dispatches pending messages first. When the queue is empty, the pacer deadline is reached and the application is not paused, it calls `update`. `WM_ACTIVATE` and `F2` synchronize pause and resume across both `Timer` and `FramePacer`; resuming never replays paused frames. Escape and window destruction post a quit message.

Smoke mode posts a quit message after the first completed update. It does not check the pixels displayed.

## Backend selection

[RenderingBackend.cpp](../../../IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp) accepts `--backend=` and `/backend=`. Values are case-insensitive. Explicit `d3d12` and `ddraw` resolve to Direct3D 12 and DirectDraw respectively. Direct2D (`D2DApp`) has been retired after hardware parity verification on `NVIDIA GeForce RTX 2070` (`G03`, commit `b54c3a8`).

`IsBackendSupported` and `BuildFallbackChain` form an extensible fallback chain for non-explicit (`Auto`), retired (legacy `--backend=d2d`), unsupported (`OpenGL`), and unknown requests; currently those requests fall back to `DDraw`, leaving room for a future `D3D12 -> OpenGL -> DDraw` chain. When an explicit supported backend (`d3d12` or `ddraw`) fails to initialize, the application fails loudly and MUST NOT silently fall back to another backend.

`D3D12App` (`IsatroniaFrame/Isatronia/Platform/D3D12App.h`) manages the Win32 window and drives swapchain lifecycle, VSync presentation, resize, and teardown through `D3D12Device` and the rendering pipeline. On initialization failure, `D3D12App::initialize()` cleans up partial resources and throws `std::runtime_error` without modal dialogs.

See the [rendering contract](../rendering/architecture.md) for the operations and capabilities exposed to callers.
