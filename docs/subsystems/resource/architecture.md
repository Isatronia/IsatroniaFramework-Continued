# Resources

English | [中文](architecture.zh.md)

## Images and ownership

Use [format factories](migration.md) for managed images. A live handle establishes identity within its manager. Check readiness, dimensions and pixel count separately. An external image remains unmanaged regardless of any numeric label.

An [Image](../../../IsatroniaFrame/Isatronia/Resource/Image.cpp) holds metadata, RGBA pixels and a loaded flag. For generated images, pass the metadata and pixels to `setImage` and mark the image ready with `setLoadState(true)`. Calling `unloadImage` clears only the flag.

`Image::getRevision() const` returns an `unsigned __int64` content version from a process-wide monotonic atomic counter. Slot reuse does not reset the counter. Move construction preserves the version. Successful `setImage`, `setLoadState`, `unloadImage` and `setPixel` calls advance it. Direct edits through `info()`, `operator[]` or `getPixelRGBA()` bypass tracking. After the last edit, refresh valid data before consumption, for example with `setLoadState(true)` on a ready image. Otherwise GPU caches may remain stale.

## WIC image decoding

`WICImageLoader` (`IsatroniaFrame/Isatronia/Resource/WICImageLoader.cpp`) loads `.jpg`, `.jpeg`, and `.png` files through the Windows Imaging Component (WIC) without depending on any rendering backend. It checks the file extension case-insensitively and verifies the WIC container format against `GUID_ContainerFormatJpeg` or `GUID_ContainerFormatPng`.

Each decoded frame becomes a managed 32-bit straight-alpha `RGBAInfo` image (`GUID_WICPixelFormat32bppRGBA`): JPEG frames are opaque (alpha `255`), and PNG frames preserve exact straight alpha.

Complete WIC decoding before reserving an Image slot. Missing, unsupported, corrupt or truncated inputs and size or dimension overflow throw without reservation or publication. If construction fails later, cancel the reservation without advancing its generation.

## BMP layout

Accept the existing RGB565, 24-bit BGR and 32-bit BGRA layouts, including 24/32-bit `BI_RGB` and the 32-bit `BI_BITFIELDS` layout in `tile.bmp` (56-byte information header, pixel offset 70). Read and validate both headers completely. Reject indexed 8-bit BMP before reading any palette, even a complete one. This restriction does not apply to indexed Aseprite files.

Check the declared pixel offset and the full extent of the four-byte-aligned rows against the actual file. Preserve row order and channels. A failed seek or short read, even one missing final padding byte, must throw and close the file without delivering an image.

## Animation clips

An [Animation](../../../IsatroniaFrame/Isatronia/Resource/Animation.cpp) stores ordered image handles. A positive frame rate or positive `Framework::Duration` can be set even when unbound. There is no 1 ms floor. Zero in `setFrameRate` or a nonpositive `setFrameDuration` throws `std::invalid_argument`. Read the interval with `getFrameDuration` or `getFrameRate`.

`setClip` rejects an empty sequence or any empty handle with `std::invalid_argument`, preserving the old clip and clock. Successful binding starts at frame zero. Idempotent `clearClip()` unbinds and releases only this animation’s shares. Both operations reset playback at the time of success. While unbound both current-frame overloads and indexed access throw `std::logic_error` before advancing or indexing.

`getCurrentImage` (including an optional controllable `TimePoint` overload) advances playback on demand. It accumulates elapsed time, advances by whole frame intervals, wraps within the clip and preserves the sub-frame remainder. `resetPlayback` resets the frame index, accumulated remainder and timer origin. `getImageByIndex` wraps the supplied index without advancing playback.

In a [clip file](../../../rcs/chara/idle.ifclip), put `path` before `anim`. Resolve relative paths from the working directory. Split frame names on commas and match extensions case-insensitively. Delegate `.bmp` to the BMP decoder and `.jpg`, `.jpeg` and `.png` to WIC. Empty clips and missing, unsupported or corrupt frames throw and release all intermediate handles. An invalid or nonpositive `framerate` falls back to 30 FPS.

## Aseprite decoding

[AseLoader](../../../IsatroniaFrame/Isatronia/Resource/AseLoader.cpp) returns an [AseDocument](../../../IsatroniaFrame/Isatronia/Resource/AseLoader.h) with canvas dimensions, color depth, composited RGBA frames, durations in milliseconds and named tag ranges with loop direction. [Sprite loading](../sprite/architecture.md) owns the conversion into playable clips.

The decoder accepts 32-bit RGBA and 8-bit indexed images with a palette. It handles raw and zlib-compressed cels. A linked cel uses the referenced frame's composited pixels. Normal alpha composition accounts for layer and cel opacity. Other blend modes have no separate implementation.

Color keying is disabled by default. When enabled, an exact four-channel match becomes transparent black before composition. Invalid tag ranges, unresolved links, missing palettes for indexed data, grayscale images and tilemap cels raise exceptions.
