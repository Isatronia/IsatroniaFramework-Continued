# IsatroniaFrame

English | [中文](architecture.zh.md)

This Windows 2D engine builds `IsatroniaFrame` as a static library separately from the runnable demo and tests. The root `CMakeLists.txt` and `CMakePresets.json` define target boundaries, and the [framework header](../IsatroniaFrame/Isatronia/IsatroniaFramework.h) provides the integration entry.

## Development

- [Build and verify](development/build.md)
- [Testing contract](development/testing.md)
- [Documentation rules](guidelines/documentation.md)
- [Change review and commits](development/workflow.md)
- [Governance CLI](development/tools.md)
- [Recoverable work](development/tasks.md)
- [C++ coding style](guidelines/cpp.md)

## Modules

[Common headers](../IsatroniaFrame/Isatronia/Common/IsatroniaCommon.h) collect exception and utility includes.

- [Framework and lifetimes](subsystems/framework/architecture.md)
- [Object lifetime and factories](subsystems/memory/architecture.md)
- [Exceptions](subsystems/exceptions/architecture.md)
- [Window and message loop](subsystems/platform/architecture.md)
- [Rendering commands](subsystems/rendering/architecture.md)
- [Resource decoding](subsystems/resource/architecture.md)
- [Migrating resource callers](subsystems/resource/migration.md)
- [Sprites and playback](subsystems/sprite/architecture.md)
- [Physics](subsystems/physics/architecture.md)
- [Internationalization](subsystems/i18n/architecture.md)
- [Demo applications](subsystems/demo/architecture.md)
