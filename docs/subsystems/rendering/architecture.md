# Rendering

English | [中文](architecture.zh.md)

## Application and backend

Application code borrows [IRenderingContext](../../../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h) from [App](../platform/architecture.md). Use `nativeWindowHandle()` for the host window, `backendType() const` for the active `BackendType` and `supports` for declared capabilities. Keep the public context and value types independent of concrete backends, `ddraw.h` and `d3d12.h`.

`RenderingContext` owns the injected backend, queues, common validation, frame sequence and published results. For new effects, developers can modify Rendering and backend source code. The front end may recognize concrete commands such as `Crossfade`. Through the internal `IRenderBackend` interface, the backend receives a batch, manages device resources and synchronization, draws and presents. It indicates whether `endFrame` must finalize the attempt and returns the actual call times, outcome and any captured pixels. It must release borrowed inputs after consumption or discard.

## Image commands

Each accepted image command occupies one place in submission order. At submission, copy the destination `RECT` and parameters such as progress by value. Borrow all input images until consumption or discard. Keep their [observers](../framework/architecture.md) valid and do not release or relocate the images during that time.

The following modes and skip rules apply to the single-image command `RenderCommand2D` in [RenderTypes.h](../../../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h).

- `Fixed` draws at native size from the destination origin by default.
- `Repeat` tiles from the destination origin, including partial edge tiles.
- `Stretch` scales one image to fill the destination.

Clip to the target without shifting the sampling origin. Skip a null or unloaded image, invalid source dimensions, insufficient pixels or an empty tiling or scaling area. Continue with the remaining commands. Skipping a command alone does not fail presentation.

## Frame interface

Call `beginFrame()`. Enqueue single images with `submit(RenderCommand2D&&)` or submit [two-image crossfades](crossfade.md). Add overlays with `drawDebugText(x, y, text)`, then call `present()` and `endFrame()`. Serialize frame control. At `present`, detach one batch atomically with respect to concurrent submissions and readback requests. Preserve queue order within images and within overlays. Inputs accepted after the cutoff belong to the next attempt. Finalizing the detached batch must not drain them.

Consume or discard each batch exactly once. Attempts before initialization, with an unavailable device or while stopped fail immediately. Stop clears pending images, text, requests and unread captures. Recovery must never replay discarded work.

On DDraw, `beginFrame()` attempts to lock the [presentation source](directdraw.md#presentation-and-capture). Preserve any `Lock` error for `present()`.

| Backend | During `present` | During `endFrame` |
|---|---|---|
| D3D12 | Finalize early failures or the VSync `Present(1, 0)` result | Keep the result |
| DDraw | Fail immediately if stopped or the surface is unavailable or unlocked. Otherwise draw in software on the locked surface | Release any held lock. Preserve an earlier failure. Otherwise report an `Unlock` failure or the result of windowed `Blt` or fullscreen `Flip` |

## Timing

Read `lastFrameTiming()` after `endFrame` for either backend. The initial `FrameTimingRecord` has `frameIndex = 0`, `FramePresentStatus::NotPresented` and zero error. Increment the logical index once per attempt, including failures. Finalization never increments it again. Record `Succeeded` with zero or `Failed` with a nonzero `HRESULT` in the `__int32` field `errorCode`.

Use `Framework::Clock` for host times. Bracket only the actual presentation call. If it never starts, set both call timestamps to the failure time. Preserve `prev.presentCallEndTime <= frameStartTime <= presentCallStartTime <= presentCallEndTime`. These times exclude any estimate of physical scanout or light emission.

## Optional readback

The public `enum class ReadbackRequestResult` describes request acceptance. Use these `IRenderingContext` operations. `FrameBufferFetch` does not indicate CPU readback.

```cpp
[[nodiscard]] virtual ReadbackRequestResult requestNextFrameReadback() = 0;
[[nodiscard]] virtual bool takeLastReadback(ReadbackImage& out) = 0;
```

Check the context before the backend capability. Report the first matching result without throwing or waiting for the GPU.

| Condition at request time | Result | Effect |
|---|---|---|
| Uninitialized, stopped or device known to be unavailable | `Unavailable` | Do not register a request |
| Running without CPU readback support | `Unsupported` | Do not register a request |
| Running with CPU readback support (D3D12 and DDraw) | `Accepted` | Register capture for the next presentation attempt |

Requests are idempotent within a batch. While readback remains available, repeated calls return `Accepted` and share one capture and one consumable result. When `present` takes a batch with a request, discard the previous unread result. Later requests belong to the next batch. Without a request, skip capture and any extra wait for it.

Acceptance does not guarantee pixels. Publish only after both capture and presentation succeed. A capture failure alone leaves the presentation result intact. If presentation fails after capture, discard the pixels. Never return stale data or retry automatically.

A successful take transfers the shared `ReadbackImage` to `out` once, even with concurrent readers. It contains `width`, `height`, `rgbaPixels` and the logical `frameIndex` of the attempt, independent of the swapchain slot. Store tightly packed RGBA8 pixels in row-major order, left to right and top to bottom. If no result is available, return `false` and leave `out` unchanged.

## Backend behavior and capabilities

D3D12 declares `HardwareAcceleration`, `AlphaBlending`, `ShaderSupport` and `D3D12Support`. DDraw declares only `AlphaBlending` for [software composition](directdraw.md#straight-alpha). Its `supports(HardwareAcceleration)` returns `false`. These declarations do not measure hardware performance.

`D3D12Device` owns the device, DXGI swapchain and debug layer. `D3D12FrameRing` manages per-frame allocators, fences and deferred release. For single images, `D3D12Renderer` uses straight alpha, point sampling for `Fixed` and `Repeat`, and linear filtering with clamped edges for `Stretch`. A cached texture requires the same live image ID, revision, width and height. Reusing a released ID must never reuse stale pixels. Before capture and presentation the sprite pipeline draws debug text with an 8×8 ASCII atlas (`0x20`–`0x7E`, visible box otherwise) without GDI, Direct2D or DirectWrite.
