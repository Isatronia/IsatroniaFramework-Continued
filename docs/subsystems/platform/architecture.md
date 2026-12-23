# Windows platform

English | [中文](architecture.zh.md)

## Window and message loop

[App.cpp](../../../IsatroniaFrame/Isatronia/Platform/App.cpp) registers the window class and forwards Win32 messages through `AppMainWndProc` to the current `App`. Window initialization failure raises `std::runtime_error`.

`run` dispatches pending messages first. When the queue is empty and the frame interval has elapsed, it calls `update` unless paused. Losing activation pauses updates and regaining it resumes them. F2 toggles pause. Escape and window destruction post a quit message.

Smoke mode posts a quit message after the first completed update. It does not check the pixels displayed.

## Backend selection

[RenderingBackend.cpp](../../../IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp) accepts `--backend=` and `/backend=`. Values are case-insensitive. Only `d2d` resolves to Direct2D. The resolver selects DirectDraw for all other requests, including missing or unknown names, Direct3D 12 and OpenGL.

See the [rendering contract](../rendering/architecture.md) for the operations and capabilities exposed to callers.
