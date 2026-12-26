# Windows platform

English | [中文](architecture.zh.md)

## Window and message loop

[App.cpp](../../../IsatroniaFrame/Isatronia/Platform/App.cpp) registers the window class and forwards Win32 messages through `AppMainWndProc` to the current `App`. Window initialization failure raises `std::runtime_error`.

`FramePacer` (`IsatroniaFrame/Isatronia/Platform/FramePacer.h`) separates frame scheduling from elapsed timing (`Timer`). Applications configure the target frame rate with `App::setFrameRate(unsigned __int32)` and query it with `App::getFrameRate()` returning `unsigned __int32` (default 60 FPS, not fixed to 60 Hz); passing zero throws `std::invalid_argument`. `App::getFramePacer` exposes read-only pacer state.

Software pacing computes exact rational deadlines anchored to an epoch without promising physical display refresh accuracy. A single-frame overrun re-anchors the schedule to the current time without accumulating offset or issuing catch-up bursts.

`run` dispatches pending messages first. When the queue is empty, the pacer deadline is reached and the application is not paused, it calls `update`. `WM_ACTIVATE` and `F2` synchronize pause and resume across both `Timer` and `FramePacer`; resuming does not replay paused frames. Escape and window destruction post a quit message.

Smoke mode posts a quit message after the first completed update. It does not check the pixels displayed.

## Backend selection

[RenderingBackend.cpp](../../../IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp) accepts `--backend=` and `/backend=`. Values are case-insensitive. Only `d2d` resolves to Direct2D. The resolver selects DirectDraw for all other requests, including missing or unknown names, Direct3D 12 and OpenGL.

See the [rendering contract](../rendering/architecture.md) for the operations and capabilities exposed to callers.
