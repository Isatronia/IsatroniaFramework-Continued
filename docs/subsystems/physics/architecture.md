# 2D physics

English | [中文](architecture.zh.md)

## World setup

[IFPhysicWorld2D](../../../IsatroniaFrame/Isatronia/Physics/IFPhysics.h) keeps actor IDs and broad-phase detectors by actor type. Call `initialize` to register the bounding box and actor managers. Set the world bounds, register actors with `registActor`, then call `initializeDetectors` to build the static index. The default detector is a [quadtree](../../../IsatroniaFrame/Isatronia/Physics/QuadTree.h).

Call `signTimer` before the first tick to establish the initial [time interval](../framework/architecture.md). `signTimer`, `resetTimer` and `PhysicsTick` accept optional controllable `TimePoint` values.

## Collision processing

`IFPhysicWorld2D` reads `Framework::Duration` from `Timer` and passes `Framework::Duration` to `PhysicsActor2D::applyForce` and `RigidBody2D::applyForce`, which convert it to floating-point seconds (`Framework::FloatSeconds`) so physics step units remain unchanged. [PhysicsTick](../../../IsatroniaFrame/Isatronia/Physics/IFPhysics.cpp) processes kinematic actors before dynamic actors. For each actor it applies gravity, advances the actor and queries the kinematic, trigger, static and dynamic detectors in that order.

The world compares candidate hitboxes directly. An overlap or containment test that succeeds invokes `onCollision` on the actor being processed. The separate [narrow-phase interface](../../../IsatroniaFrame/Isatronia/Physics/Detectors.h) is unused in this loop.

Each moving actor enters its index after the world bounds check. The tick clears both moving indexes at the end. The loop queries the trigger index but does not insert trigger actors.

## Cleanup

`clear` releases registered actors and resets the detectors. It leaves the stored ID lists intact. Do not assume that another tick on the same world starts from an empty registration list.
