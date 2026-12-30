# Two-image linear crossfades

English | [中文](crossfade.zh.md)

## Submission

Submit a single `Crossfade` command through `IRenderingContext`. The effect takes [images](../resource/architecture.md#images-and-ownership) A and B and caller-supplied progress `p`. The destination `RECT` specifies placement. The effect keeps no clock or playback position. Each submission can increase or decrease progress. If `p` is `NaN`, the context returns `false` at submission and enqueues neither image.

Use two loaded images of the same positive width and height. Pair pixels at the same source coordinates and draw at native size from the destination origin without resampling. If either dimension differs between images, the context must report failure to the caller at submission and enqueue neither image, even at an endpoint. For example, a 16×8 image and an 8×16 image fail despite having the same pixel count.

Enqueue both images atomically under the [image command rules](architecture.md#image-commands). For example, changing the caller’s `p` or `RECT` after submission leaves the queued draw unchanged. If a [batch](architecture.md#frame-interface) contains a crossfade between two single-image commands, draw the pair once in that position. The single-image interface and skip rules remain unchanged.

## Effect calculation

Scalar interpolation uses `std::lerp` and permits extrapolation. For a crossfade, clamp progress first. Values of `-1, 0, 0.5, 1, 2` give weights `0, 0, 0.5, 1, 1` for B. At the endpoints the selected image still composites over the background.

Use the decoded straight RGBA values after any [configured color key](../sprite/architecture.md#sprite-configuration) has been applied. Opaque green remains visible without a key. Neither backend applies a second color key.

Normalize encoded channels to [0, 1] without converting to linear light. For each RGB channel let `C` be its straight value and `a` the pixel alpha. From the two pixels and progress alone, the effect returns premultiplied RGB `P` and alpha `a` at full calculation precision. It does not read the background or hold image resources.

- `t = clamp(p, 0, 1)`
- `a = (1 − t) × aA + t × aB`
- `P = (1 − t) × aA × CA + t × aB × CB`

## Backend composition

The backend composites `(P, a)` over the existing destination D exactly once. With no destination alpha, use `aD = 1`. If `a = 0`, leave D unchanged. Otherwise compute the output alpha and straight channel as follows.

- `aOut = a + (1 − a) × aD`
- `COut = (P + (1 − a) × aD × CD) / aOut`

Quantize only the composited result to the destination format. Multiplying `P` by `a` again darkens translucent pixels. Drawing A and B separately can expose the background even when both are opaque.

The D3D12 shader samples both textures. Match the blend state to its premultiplied output. Apply the [texture cache rules](architecture.md#backend-behavior-and-capabilities) to each input independently and reuse both valid textures when only progress changes. DirectDraw passes the software effect result to its surface compositor without first converting it to RGBA8.

## Backend checks

At `p = 0.5`, expect approximately these 8-bit RGB values. Colors are opaque unless marked transparent.

| A | B | Background | Output RGB |
|---|---|---|---|
| Black | White | Green | (128, 128, 128) |
| Fully transparent blue | Red | Black | (128, 0, 0) |
| Red | Blue | Green | (128, 0, 128) |

Check all five progress values and consecutive pair changes against an independent reference. Include two transparent inputs and a translucent destination in pixel tests. To detect early rounding, repeat the transparent blue to red midpoint over white on a DirectDraw target with 8 bits per channel. Rounding halves up gives green and blue values of 128. Rounding the mixed alpha to 128/255 before composition gives 127 instead.

For each backend that supports [readback](architecture.md#optional-readback), compare the matching successful frame with the expected pixels. Record the target format and per-channel quantization tolerance. D3D12 can be checked independently. Cross-backend verification requires results from both D3D12 and DirectDraw. An unsupported request, missing or stale pixels, or agreement between backends alone cannot establish correctness.
