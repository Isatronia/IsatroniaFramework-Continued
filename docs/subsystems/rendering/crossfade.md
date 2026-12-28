# Two-image linear crossfades

English | [中文](crossfade.zh.md)

## Submission

Submit two borrowed [images](../resource/architecture.md#images-and-ownership) A and B, one destination `RECT` and progress `p` to `IRenderingContext` as a single command. The caller supplies progress on every submission. The renderer keeps no playback position. Each command uses its own pair and progress, even when progress decreases.

Use two loaded images of the same positive width and height. Pair pixels at the same source coordinates and draw at native size from the destination origin without resampling. If either dimension differs between images, the context must report failure to the caller at submission and enqueue neither image, even at an endpoint. For example, a 16×8 image and an 8×16 image fail despite having the same pixel count.

A valid pair occupies one position in the same submission order as [single-image commands](architecture.md#image-commands). The existing single-image call and its skip rules remain unchanged. Keep both observers valid and both images alive and in place until the command is consumed or discarded with its [batch](architecture.md#frame-interface). Never draw just one half of a rejected pair or replay a discarded pair.

## Pixel calculation

Scalar interpolation uses `std::lerp` and permits extrapolation. For a crossfade, clamp progress first. Values of `-1, 0, 0.5, 1, 2` give weights `0, 0, 0.5, 1, 1` for B. At the endpoints the selected image still composites over the background.

Use the decoded straight RGBA values after any [configured color key](../sprite/architecture.md#sprite-configuration) has been applied. Opaque green remains visible without a key. Neither backend applies a second color key.

Normalize encoded channels to [0, 1] without converting to linear light. For each RGB channel let `C` be its straight value and `a` the pixel alpha. Compute the mixed alpha `a` and premultiplied channel `P` from the two pixels and progress alone.

- `t = clamp(p, 0, 1)`
- `a = (1 − t) × aA + t × aB`
- `P = (1 − t) × aA × CA + t × aB × CB`

Composite this single source over the existing destination D exactly once. With no destination alpha, use `aD = 1`. If `a = 0`, leave D unchanged. Otherwise compute the output alpha and straight channel as follows.

- `aOut = a + (1 − a) × aD`
- `COut = (P + (1 − a) × aD × CD) / aOut`

Keep the mixed values at full calculation precision until composition. Multiplying `P` by `a` again darkens translucent pixels. Drawing A and B separately can expose the background even when both are opaque.

## Backend checks

D3D12 reuses both valid cached textures when only progress changes. Apply the [texture cache rules](architecture.md#backend-behavior-and-capabilities) to each input independently. DirectDraw uses the same pixel calculation in software and rounds the composited result to the destination format.

At `p = 0.5`, expect approximately these 8-bit RGB values. Colors are opaque unless marked transparent.

| A | B | Background | Output RGB |
|---|---|---|---|
| Black | White | Green | (128, 128, 128) |
| Fully transparent blue | Red | Black | (128, 0, 0) |
| Red | Blue | Green | (128, 0, 128) |

Check all five progress values and consecutive pair changes against an independent reference. Include two transparent inputs and a translucent destination in pixel tests.

For each backend that supports [readback](architecture.md#optional-readback), compare the matching successful frame with the expected pixels. Record the target format and per-channel quantization tolerance. D3D12 can be checked independently. Cross-backend verification requires results from both D3D12 and DirectDraw. An unsupported request, missing or stale pixels, or agreement between backends alone cannot establish correctness.
