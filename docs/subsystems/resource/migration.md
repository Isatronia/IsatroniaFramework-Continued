# Migrating resource callers

English | [中文](migration.zh.md)

## Choose a factory

Replace loader registration, static creation and automatic Sprite dispatch with the [App root](../memory/architecture.md). Select the format explicitly with `app.factory().create(desc)`. Supply paths and applicable options on each load. Indexed 8-bit BMP support is deferred. Convert such inputs to a [supported layout](architecture.md#bmp-layout) before migration. Two custom factories can handle the same extension independently. No common loader base or route lock is required.

A factory assembles objects and returns strong handles. A loader reads, parses and decodes. A concrete factory can delegate down to loaders but cannot create other factories or dispatch recursively. Run file operations and user code outside manager locks. Keep descriptors, views, options and results out of reusable framework factories. A temporary descriptor may expire before loading. Results can outlive the factory. Custom loaders must support simultaneous calls when shared.

## Replace IDs and observers

Use the App's own manager throughout creation, replacement and [submission](../rendering/architecture.md#image-commands). Separate test environments may each own a manager. Never combine their managed inputs, even in one crossfade. The [old pool](../framework/architecture.md) is reserved for legacy Physics and its compatibility code. Never convert between ownership systems or recover ownership from a numeric ID.

Keep a `Handle<T>` for writes or a `Handle<const T>` for sustained reads. Limit a reference to the lifetime protected by its owner. Value members need no separate slot. A Sprite may retain animations or images, an animation may retain images and an image retains no resources. Users may share an image across animations and must prevent cycles through their own objects and captures.

## Commit a replacement

Build into local handles. Finish all potentially throwing work before committing the replacement without throwing. On failure release temporary handles, buffers and native resources, propagate the exception and preserve the previous selection, playback progress and ownership. For example, a truncated second BMP frame must leave the original sprite playable and the file available for repair and retry.

Use [clearClip](architecture.md#animation-clips) to unbind. After submitting a [sprite frame](../sprite/architecture.md#playback-and-release), the caller can release its handle and replace the sprite. The queued frame remains available. Follow the [shutdown order](../platform/architecture.md#application-lifecycle) before destroying borrowed inputs.
