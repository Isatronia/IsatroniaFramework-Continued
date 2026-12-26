# Resources

English | [中文](architecture.zh.md)

## Images and ownership

`Isatronia::Resource` uses the [framework](../framework/architecture.md) resource manager specialized for each asset type. `ImageManager` and `AnimationManager` have separate ID spaces. A lookup returns an observer whose use must end before the managed object is released.

An [Image](../../../IsatroniaFrame/Isatronia/Resource/Image.cpp) holds metadata, RGBA pixels and a loaded flag. For generated images, pass the metadata and pixels to `setImage` and mark the image ready with `setLoadState(true)`. Calling `unloadImage` clears only the flag.

`Image::getRevision() const` returns an `unsigned __int64` revision drawn from a process-wide atomic monotonic counter (surviving `ImageManager::clear()` and slot replacement), bumped on `initialize`, `setImage`, `setLoadState`, `unloadImage`, `setPixel`, and `finalize` (and preserved across move construction). GPU texture caches can use this revision to detect resource ID reuse or pixel replacement in $O(1)$. Direct mutations through non-const accessors (`info()`, `operator[]`, and `getPixelRGBA()`) bypass revision tracking and may leave GPU caches stale.

## Animation clips

An [Animation](../../../IsatroniaFrame/Isatronia/Resource/Animation.cpp) owns an ordered sequence of image IDs and stores its frame duration as `Framework::Duration` instead of integer milliseconds. Replacing the clip, finalizing the animation or destroying it releases the clip's images. Use a nonempty clip and a positive frame rate or positive duration (no 1 ms floor); passing zero to `setFrameRate(unsigned __int32)` or a non-positive duration to `setFrameDuration` throws `std::invalid_argument`. `getFrameDuration` and `getFrameRate` expose the configured interval.

`getCurrentImage` (including an optional controllable `TimePoint` overload) advances playback on demand. It accumulates elapsed time, advances by whole frame intervals, wraps within the clip and preserves the sub-frame remainder. `resetPlayback` resets the frame index, accumulated remainder and timer origin. `getImageByIndex` wraps the supplied index without advancing playback.

In a [clip file](../../../rcs/chara/idle.ifclip), put `path` before `anim`. A relative base path starts at the process working directory. The loader takes comma-separated frame names with a lowercase `.bmp` extension and loads them through [BitmapLoader](../../../IsatroniaFrame/Isatronia/Resource/Bitmap.cpp). The `framerate` field supplies frames per second; `AnimationLoader::load` falls back to default 30 FPS if parsing fails or the value is non-positive.

## Aseprite decoding

[AseLoader](../../../IsatroniaFrame/Isatronia/Resource/AseLoader.cpp) returns an [AseDocument](../../../IsatroniaFrame/Isatronia/Resource/AseLoader.h) with canvas dimensions, color depth, composited RGBA frames, durations in milliseconds and named tag ranges with loop direction. [Sprite loading](../sprite/architecture.md) owns the conversion into playable clips.

The decoder accepts 32-bit RGBA and 8-bit indexed images with a palette. It handles raw and zlib-compressed cels. A linked cel uses the referenced frame's composited pixels. Normal alpha composition accounts for layer and cel opacity. Other blend modes have no separate implementation.

Color keying is disabled by default. When enabled, an exact four-channel match becomes transparent black before composition. Invalid tag ranges, unresolved links, missing palettes for indexed data, grayscale images and tilemap cels raise exceptions.
