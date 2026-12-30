# Sprites

English | [中文](architecture.zh.md)

## Loader registration

Call `SpriteLoaderFactory::getInstance().initializeDefault()` before loading built-in formats. Repeating a successful initialization has no effect. The [factory](../../../IsatroniaFrame/Isatronia/Sprite/SpriteLoader.cpp) takes ownership of each [ISpriteLoader](../../../IsatroniaFrame/Isatronia/Sprite/SpriteLoader.h) and compares lowercase extensions including the leading dot. A null loader, an empty extension or a route already registered by another loader fails registration. Loading an unregistered extension throws.

Registration uses an exclusive lock. Loading holds a shared lock through the loader call. Custom loaders must allow concurrent calls and avoid registering routes during loading.

## Aseprite clips

The [Aseprite adapter](../../../IsatroniaFrame/Isatronia/Sprite/AseSpriteLoader.cpp) accepts `.ase` and `.aseprite`. It turns each tag in the [decoded resource](../resource/architecture.md) into a fixed-scale animation. Frames run in increasing order, including both endpoints, regardless of tag direction. Overlapping ranges get separate images. Without tags, one clip named `animation` spans all frames.

Each clip uses a single frame duration. Nonpositive frame durations count as 100 ms. The adapter passes the integer mean duration in milliseconds directly to `Animation::setFrameDuration` as `std::chrono::milliseconds`, preserving exact millisecond intervals including durations above 1000 ms.

## Sprite configuration

An [`.ifsprite` file](../../../rcs/sprites/charaSprite.ifsprite) selects one of two forms. Mixing them or supplying neither raises an error. Relative paths resolve from the process working directory. The tracked character example uses `sprite=rcs/chara/chara.ase`.

- `sprite` delegates to the Aseprite adapter and uses its scale mode regardless of the configuration's `mode`.
- Each `clip <name>` points to a [clip file](../resource/architecture.md), supporting mixed BMP, JPEG, and PNG `.ifclip` entries. The [configuration loader](../../../IsatroniaFrame/Isatronia/Sprite/IfspriteSpriteLoader.cpp) recognizes `fixed` (default), `repeat` and the literal spelling `strech` for stretching. Duplicate clip keys release the previous animation ID, and any loading failure rolls back all previously loaded animations and images before rethrowing.

Both forms accept `TransparentKeyRGB` in `#RRGGBBAA` format. Invalid values throw. The Aseprite adapter passes the configured key to the decoder. For named clips the configuration loader applies the same four-channel matching rule across all loaded frames, refreshing the `Image` revision via `setLoadState(true)` when any pixel changes.

## Playback and release

[Sprite::apply](../../../IsatroniaFrame/Isatronia/Sprite/Sprite.cpp) rejects an empty animation map or an unknown nonempty default name before releasing existing animations. On success the sprite takes ownership of the animation IDs. Replacing, finalizing or destroying the sprite releases them.

Built-in loaders select the first entry of an unordered map. Select a known clip with `setCurrentAnimClip` when the starting pose matters. An unknown name leaves the current selection unchanged. `getRenderingTarget` returns an observer of the current frame.
