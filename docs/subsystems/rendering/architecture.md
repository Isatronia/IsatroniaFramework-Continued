# Rendering

English | [中文](architecture.zh.md)

## Image commands

[RenderTypes.h](../../../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h) defines `RenderCommand2D`. Each command carries an image, a destination `RECT` and a scaling mode. Keep the image alive until the backend consumes the command. See [Framework](../framework/architecture.md) for observer lifetime.

- `Fixed` requests native size at the destination origin. This is the default.
- `Repeat` requests tiles across the destination.
- `Stretch` requests one image scaled to fill the destination.

## Frame interface

[IRenderingContext](../../../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h) accepts commands through `submit` and flushes them through `present`. The default implementations of `beginFrame`, `endFrame` and `drawDebugText` do nothing. The context also exposes the native window handle.

## Capability queries

Use `supports` to check optional features. [D2DApp](../../../IsatroniaFrame/Isatronia/Platform/D2DApp.h) reports hardware acceleration and alpha blending. [DDApp](../../../IsatroniaFrame/Isatronia/Platform/DDApp.h) reports no optional capabilities. These are backend declarations, not hardware measurements. See [Windows platform](../platform/architecture.md) for runtime selection.
