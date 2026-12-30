# Windows platform

English | [中文](architecture.zh.md)

## Window and message loop

[App.cpp](../../../IsatroniaFrame/Isatronia/Platform/App.cpp) registers the window class and forwards Win32 messages through `AppMainWndProc` to the current `App`.

`FramePacer` (`IsatroniaFrame/Isatronia/Platform/FramePacer.h`) separates frame scheduling from elapsed timing (`Timer`). Applications configure the target frame rate with `App::setFrameRate(unsigned __int32)` and query it with `App::getFrameRate()` returning `unsigned __int32` (default 60 FPS, not fixed to 60 Hz). `App::setFrameRate(unsigned __int32)` and `FramePacer` reject zero and any value exceeding the clock's expressible ticks per second (`FramePacer::maxTargetFrameRate()`, e.g., `1,000,000,000` Hz on a nanosecond `steady_clock`) by throwing `std::invalid_argument`. `App::getFramePacer` exposes read-only pacer state.

Software pacing computes exact rational deadlines anchored to an epoch without promising physical display refresh accuracy. Overruns use **Skip Missed Frames** semantics: on overrun, `FramePacer` preserves the original epoch and computes in $O(1)$ the next deadline strictly later than the current time, consuming at most one frame without catch-up bursts and without changing scheduling phase. `overrunCount()` counts overrun events, not skipped frames. `resume()`, `reset()`, and `setTargetFrameRate()` each re-anchor independently.

`run` dispatches pending messages first. When the queue is empty, the pacer deadline is reached and the application is not paused, it calls `update`. `WM_ACTIVATE` and `F2` synchronize pause and resume across both `Timer` and `FramePacer`; resuming never replays paused frames. Escape and window destruction post a quit message.

Smoke mode posts a quit message after the first completed update. It does not check the pixels displayed.

## Backend selection

[RenderingBackend.cpp](../../../IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp) accepts `--backend=` and `/backend=` with case-insensitive values. `IsBackendSupported` and `BuildFallbackChain` resolve explicit `d3d12` and `ddraw` to Direct3D 12 and DirectDraw respectively. Default or unknown requests, `Auto`, retired `d2d` and unsupported `opengl` or `gl` select DDraw. If an explicitly selected supported backend fails to initialize, report the failure. The application MUST NOT silently switch to another backend.

## Application lifecycle

The startup entry creates the selected backend and injects it into a single `App` through its [rendering context](../rendering/architecture.md). `App` owns the window, message loop and context. Application code borrows the context for drawing and queries. Only startup needs to know the concrete backend.

1. Create the window before initializing device resources with the handle and client size. If window or backend initialization fails, release partially created resources and throw `std::runtime_error` identifying the failed step. Do not enter the loop. The [library error reporting rule](../exceptions/architecture.md#reporting-and-termination) prohibits dialogs throughout window and backend operations, including initialization and presentation.
2. Pass size changes to the active backend. D3D12 ignores zero or unchanged sizes and waits for in-flight work before resizing the swapchain. A move alone must not force a GPU wait. Stop rendering if synchronization or resize fails.
3. On shutdown or partial initialization failure, stop submissions, join workers and consume or discard queued work. Stop rendering before derived members holding external images are destroyed. Finish device work and release backend resources before window teardown. Release factories and handles before [manager destruction](../memory/architecture.md). Restart with no pending commands, readbacks or stale textures.

## Windowed DirectDraw

Use client coordinates for drawing and debug text. After a nonzero resize, the [DirectDraw presentation source](../rendering/directdraw.md#presentation-and-capture) must match the new client size before drawing resumes. Ignore zero dimensions. If resizing fails, stop rendering and discard pending work.

For each windowed `Blt`, map the current client rectangle to screen coordinates on the primary surface, even after a move without a size change. Clip output to the visible client area, including the GDI overlay. Keep source pixels aligned when the window is partly off screen or obscured. Moving the window must not shift or crop the captured image.

## Migrating applications

Replace the `DDApp` or `D3D12App` base class and its header with `App` from `Platform/App.h`. Keep application update logic in one subclass. Use [IsatroniaFramework.h](../../../IsatroniaFrame/Isatronia/IsatroniaFramework.h) for shared declarations. Route submission, timing and readback through `IRenderingContext`. Remove the dependency on `D3D12Renderer.h` for `ReadbackImage`. Keep device diagnostics inside backend-specific code.
