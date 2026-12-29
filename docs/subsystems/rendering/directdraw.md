# DirectDraw rendering

English | [中文](directdraw.zh.md)

## Presentation and capture

[DDBackend](../../../IsatroniaFrame/Isatronia/Rendering/DDBackend.cpp) uses one back buffer for drawing, capture and presentation within a [frame](architecture.md#frame-interface). Start each frame with opaque black. Draw images in submission order. For a requested [readback](architecture.md#optional-readback), copy the entire rendered source from the locked buffer after drawing and before `Unlock`. A frame with no images yields opaque black.

In [windowed mode](../platform/architecture.md#windowed-directdraw), use that buffer as the source of `Blt`. In exclusive fullscreen, draw into the attached back buffer that `Flip` makes visible. A failed draw or unlock prevents presentation. Discard pending pixels on failure or stop. Only after successful presentation may the context publish the capture with that attempt's frame index.

Draw GDI debug text after successful presentation. It is absent from DDraw readback. To compare both backends, keep text away from the sample points. Verify the actual presentation source and destination separately from the call result. Readback cannot show desktop occlusion or scanout.

## Surface formats

Use the locked surface's bit depth, channel masks and signed byte pitch. Advance rows by pitch and pixels by the storage size below. Validate the layout and offsets before access. Leave row padding untouched. Reject unsupported layouts, including 8-bit indexed surfaces. Report initialization errors through the [application lifecycle](../platform/architecture.md#application-lifecycle) and frame errors through [frame timing](architecture.md#timing).

| Format | Bytes per pixel | RGB bits | Alpha on readback |
|---|---:|---|---|
| RGB555 | 2 | 5/5/5 | 255 |
| RGB565 | 2 | 5/6/5 | 255 |
| RGB888 | 3 | 8/8/8 | 255 |
| XRGB8888 | 4 | 8/8/8 | 255 regardless of X |
| ARGB8888 | 4 | 8/8/8 | Stored 8-bit alpha |

## Sampling

Include the top and left edges, exclude the bottom and right. Clip before addressing the surface. For each axis let `i` be the offset from the original destination origin, `S` the source extent and `D` the destination extent. Use the full image and destination even across 64-row work partitions.

| Mode | Source index |
|---|---|
| `Fixed` | `i` with `D = S` |
| `Repeat` | `i mod S` |
| `Stretch` | `floor(i × S / D)` |

For example, stretching three pixels to five selects `0, 0, 1, 1, 2`. Clipping the first two leaves `1, 1, 2`.

## Straight alpha

Use Source Over on encoded color values without linearization. Normalize straight RGBA channels to [0, 1]. For source `s` and destination `d`, treat missing destination alpha as 1. A transparent source leaves the destination unchanged. Otherwise compute output alpha and each straight color channel as follows.

- `Ao = As + Ad × (1 − As)`
- `Co = (Cs × As + Cd × Ad × (1 − As)) / Ao`

For an n-bit channel let `M = 2^n − 1`. Store `round(C × M)` after each blend, use `stored / M` for the next blend and return `round(255 × stored / M)` on readback. Round halves up. Apply the same rule to stored alpha.

Compare DDraw bytes exactly against an independent reference that quantizes each write. For one opaque write from RGBA8, the maximum deviation from the input is 4 for a 5-bit channel, 2 for 6 bits and 0 for 8 bits.

On an opaque blue target with 8 bits per channel, red with alpha 255, 0 or 128 yields red, blue or RGB (128, 0, 127) respectively. If both red and blue have alpha 128, red over blue yields RGBA (170, 0, 85, 192).

## Migrating green backgrounds

Pure green follows the same alpha rules as any other color. There is no backend color key or compatibility switch. For legacy opaque green backgrounds, add `TransparentKeyRGB=#00FF00FF` to the [sprite configuration](../sprite/architecture.md#sprite-configuration). Both the [Aseprite decoder](../resource/architecture.md#aseprite-decoding) and the named clip loader convert only exact RGBA matches to transparent black. Green with alpha 128 still blends. For generated images, supply the intended alpha directly.
