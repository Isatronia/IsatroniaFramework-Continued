# Rendering

English | [中文](architecture.zh.md)

## Image commands

[RenderTypes.h](../../../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h) defines `RenderCommand2D`. Each command carries an image, a destination `RECT` and a scaling mode. Keep the image alive until the backend consumes the command. See [Framework](../framework/architecture.md) for observer lifetime.

- `Fixed` requests native size at the destination origin. This is the default.
- `Repeat` requests tiles across the destination.
- `Stretch` requests one image scaled to fill the destination.

## Frame interface

[IRenderingContext](../../../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h) accepts commands through `submit` and flushes them through `present`. The default implementations of `beginFrame`, `endFrame` and `drawDebugText` do nothing. The context also exposes the native window handle and `lastFrameTiming()`.

`RenderTypes.h` defines `FramePresentStatus` (`NotPresented`, `Succeeded`, `Failed`) and `FrameTimingRecord` (`frameIndex`, `frameStartTime`, `presentCallStartTime`, `presentCallEndTime`, `status`, `errorCode`). The initial unpresented state has `frameIndex` 0 and status `FramePresentStatus::NotPresented`. `errorCode` is `__int32` (`0` on success, or the `HRESULT` error code on failure). Timestamps record host software API call times using `Framework::Clock` (`steady_clock`), not physical display scanout or photon emission time.

Records increment `frameIndex` per presentation attempt, keep timestamps monotonic within each frame (`frameStartTime <= presentCallStartTime <= presentCallEndTime`) and across consecutive frames (`prev.presentCallEndTime <= next.frameStartTime`), and distinguish succeeded from failed presentations. `D2DApp` records the result during `present()` (covering `EndDraw` or unavailable render target / stopped state). `DDApp` records immediate failure during `present()` when the surface is unavailable, unlocked or stopped, and finalizes successful or failed `Unlock`, `Flip` or `Blt` outcomes during `endFrame()`.

Each `present()` attempt consumes or discards all pending `RenderCommand2D` commands and debug text entries belonging to that frame regardless of success or failure. `DDApp::endFrame()` and `stopRendering()` likewise discard pending commands and debug text on failure or stop paths, so failed frames never leak stale `ObserverPtr<Image>` commands into subsequent frames.

## Capability queries

Use `supports` to check optional features. [D2DApp](../../../IsatroniaFrame/Isatronia/Platform/D2DApp.h) reports hardware acceleration and alpha blending. [DDApp](../../../IsatroniaFrame/Isatronia/Platform/DDApp.h) reports no optional capabilities. These are backend declarations, not hardware measurements. See [Windows platform](../platform/architecture.md) for runtime selection.
