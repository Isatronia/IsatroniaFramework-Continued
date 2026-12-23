# Demo

English | [中文](architecture.zh.md)

## Runnable application

[WinMain](../../../IsatroniaDemoProject/Code/Main.cpp) uses the [platform's backend selection](../platform/architecture.md) to instantiate `DemoApp<D2DApp>` or `DemoApp<DDApp>`. It initializes the application and returns the result of its message loop. An exception escaping construction, initialization or the loop displays “Demo failed to start.” and returns 1.

[DemoApp](../../../IsatroniaDemoProject/Code/Windows/DemoApp.cpp) generates a 64 × 64 image of alternating blue squares in memory. Each square measures 8 × 8 pixels. Each update begins a frame, submits the tile in repeat mode across the client area, presents and ends the frame. An invalid or unloaded [image](../resource/architecture.md) skips submission while the rest of the frame still runs.

## Smoke test

Pass `--smoke-test` to enable [platform smoke mode](../platform/architecture.md). Run without that flag to inspect the pattern and check coverage after resizing.

## Engine sample

The separate [DemoGame sample](../../../IsatroniaFrame/Demo/DemoGame.cpp) illustrates a scene with [sprites](../sprite/architecture.md) and [physics](../physics/architecture.md). The checkerboard application does not instantiate this scene.

`GameObjectSprite` owns an actor ID. Registering the object with `Stage` registers its actor in the world and moves the object into the corresponding actor group. Lookup uses the group and a one-based index. An invalid index returns an empty observer.

`Stage::onPhysics` advances the world. With a rendering context attached, `onRendering` submits static, dynamic and kinematic groups in that order. Each command places the sprite image in the actor's hit box offset by the negative camera position.
