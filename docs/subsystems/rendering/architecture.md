# Rendering

English | [中文](architecture.zh.md)

## Image commands

[RenderTypes.h](../../../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h) defines `RenderCommand2D`. Each command carries an image, a destination `RECT` and a scaling mode. Keep the image alive until the backend consumes the command. See [Framework](../framework/architecture.md) for observer lifetime.

- `Fixed` requests native size at the destination origin. This is the default.
- `Repeat` requests tiles across the destination.
- `Stretch` requests one image scaled to fill the destination.

## Frame interface

[IRenderingContext](../../../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h) accepts commands through `submit` and flushes them through `present`. The default implementations of `beginFrame`, `endFrame` and `drawDebugText` do nothing. The context also exposes the native window handle, `backendType() const` returning the active `BackendType`, and `lastFrameTiming()`.

`RenderTypes.h` defines `FramePresentStatus` (`NotPresented`, `Succeeded`, `Failed`) and `FrameTimingRecord` (`frameIndex`, `frameStartTime`, `presentCallStartTime`, `presentCallEndTime`, `status`, `errorCode`). The initial unpresented state has `frameIndex` 0 and status `FramePresentStatus::NotPresented`. `errorCode` is `__int32` (`0` on success, or the `HRESULT` error code on failure). Timestamps record host software API call times using `Framework::Clock` (`steady_clock`), not physical display scanout or photon emission time.

Records increment `frameIndex` per presentation attempt, keep timestamps monotonic within each frame (`frameStartTime <= presentCallStartTime <= presentCallEndTime`) and across consecutive frames (`prev.presentCallEndTime <= next.frameStartTime`), and distinguish succeeded from failed presentations. `D3D12App` records the result during `present()` (covering unavailable device or stopped state and the `Present(1, 0)` VSync call outcome). `D2DApp` records the result during `present()` (covering `EndDraw` or unavailable render target / stopped state). `DDApp` records immediate failure during `present()` when the surface is unavailable, unlocked or stopped, and finalizes successful or failed `Unlock`, `Flip` or `Blt` outcomes during `endFrame()`.

Each `present()` attempt consumes or discards all pending `RenderCommand2D` commands and debug text entries belonging to that frame regardless of success or failure. `D3D12App::stopRendering()`, `DDApp::endFrame()`, and `DDApp::stopRendering()` (as well as failed or stopped presentation paths in `D3D12App`) likewise discard pending commands and debug text, so failed or stopped frames never leak stale `ObserverPtr<Image>` commands into subsequent frames.

The Direct3D 12 2D pipeline splits responsibilities across `D3D12Device` (`IsatroniaFrame/Isatronia/Rendering/D3D12Device.h`, device, DXGI swapchain, and debug layer), `D3D12FrameRing` (`IsatroniaFrame/Isatronia/Rendering/D3D12Frame.h`, per-frame command allocator, fence synchronization, and deferred resource release), and `D3D12Renderer` (`IsatroniaFrame/Isatronia/Rendering/D3D12Renderer.h` with `Sprite.hlsl`, straight-alpha blending for `Fixed`, `Repeat`, and `Stretch`, and a revision-checked texture cache keyed by image ID and invalidated when `(revision, width, height)` changes).

`D3D12App::drawDebugText` uses a built-in 8×8 ASCII bitmap font atlas (`0x20`–`0x7E`, rendering a visible fallback box for characters outside `0x20`–`0x7E`) with no GDI, Direct2D, or DirectWrite dependency, drawn through the 2D sprite pipeline before `Present`.

## Capability queries

Use `supports` to check optional features. `D3D12App` (`IsatroniaFrame/Isatronia/Platform/D3D12App.h`) declares `HardwareAcceleration`, `AlphaBlending`, `ShaderSupport`, and `D3D12Support`. [D2DApp](../../../IsatroniaFrame/Isatronia/Platform/D2DApp.h) reports hardware acceleration and alpha blending. [DDApp](../../../IsatroniaFrame/Isatronia/Platform/DDApp.h) reports no optional capabilities. These are backend declarations, not hardware measurements. See [Windows platform](../platform/architecture.md) for runtime selection.
