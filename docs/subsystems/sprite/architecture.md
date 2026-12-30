# Sprites

English | [中文](architecture.zh.md)

## Format selection

Choose the [format factory](../resource/migration.md) explicitly. For direct Aseprite loads supply a path and per-call `LoadOptions`. For `.ifsprite` supply only a path. Its color key comes exclusively from the file and defaults to disabled.

Validate the selected format. Unknown formats and malformed data throw. A failed nested clip load rolls back both levels of assembly.

## Aseprite clips

The [Aseprite adapter](../../../IsatroniaFrame/Isatronia/Sprite/AseSpriteLoader.cpp) accepts `.ase` and `.aseprite`. It turns each tag in the [decoded resource](../resource/architecture.md) into a fixed-scale animation. Frames run in increasing order, including both endpoints, regardless of tag direction. Overlapping ranges get separate images. Without tags, one clip named `animation` spans all frames.

Each clip uses a single frame duration. Nonpositive frame durations count as 100 ms. The adapter passes the integer mean duration in milliseconds directly to `Animation::setFrameDuration` as `std::chrono::milliseconds`, preserving exact millisecond intervals including durations above 1000 ms.

## Sprite configuration

An [`.ifsprite` file](../../../rcs/sprites/charaSprite.ifsprite) selects one of two forms. Mixing them or supplying neither raises an error. Relative paths resolve from the process working directory. The tracked character example uses `sprite=rcs/chara/chara.ase`.

- `sprite` delegates to the Aseprite adapter and uses its scale mode regardless of the configuration's `mode`.
- Each `clip <name>` points to a [clip file](../resource/architecture.md), supporting mixed BMP, JPEG, and PNG `.ifclip` entries. The [configuration loader](../../../IsatroniaFrame/Isatronia/Sprite/IfspriteSpriteLoader.cpp) recognizes `fixed` (default), `repeat` and the literal spelling `strech` for stretching. The last duplicate clip wins and other holders retain the displaced animation, and any loading failure rolls back all previously loaded animations and images before rethrowing.

Both forms accept `TransparentKeyRGB` in `#RRGGBBAA` format. Invalid values throw. The Aseprite adapter passes the configured key to the decoder. For named clips the configuration loader applies the same four-channel matching rule across all loaded frames, refreshing the `Image` revision via `setLoadState(true)` when any pixel changes.

## Playback and release

`Sprite::apply` validates the entire map before replacement. Reject an empty map, any empty animation handle or an unknown nonempty default name. An unbound animation is allowed and propagates its frame access error. Replacement and destruction release only the sprite’s own shares.

Built-in factories select the first unordered map entry. Use `setCurrentAnimClip` for a specific starting pose. An unknown name leaves selection unchanged and lookup returns an empty handle without insertion. `getRenderingTarget()` returns a strong frame handle. An unassembled or moved-from sprite throws `std::logic_error` on frame access.
