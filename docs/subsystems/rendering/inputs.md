# Render input lifetime

English | [中文](inputs.zh.md)

The queue must retain one `Handle<const Image>` per managed input until consumption or discard, even for two uses of one image. Either input can instead be an explicit external borrow. Its caller keeps the image alive at a stable address through that interval. Backends borrow only during processing. A delayed presentation result does not extend that interval.

Serialize writes against consumption. Handles do not freeze pixels. Reject invalid crossfades atomically at submission. Recheck both inputs at consumption, skipping the entire pair if either is invalid or sizes differ. Continue with later commands. On failure or discard release each share exactly once without holding locks that could deadlock reentrant destruction.

Both backends draw valid consumption-time content under the [revision rules](../resource/architecture.md#images-and-ownership). Distinguish managed instance and ObjectID from external addresses. Reuse a texture only for the same live image, dimensions and version. A repeated slot, full ID or address alone cannot establish a match. Update each changed resident texture independently. Progress alone requires no upload. Retire GPU storage by fence without retaining CPU images in the cache.
