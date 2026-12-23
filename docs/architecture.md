# IsatroniaFrame

English | [中文](architecture.zh.md)

This Windows 2D engine separates the framework library from the runnable demo. Start with the [solution](../IsatroniaFrame.sln) for project boundaries and the [framework header](../IsatroniaFrame/Isatronia/IsatroniaFramework.h) for integration.

## Development

- [Build and verify](development/build.md)
- [Documentation rules](guidelines/documentation.md)
- [Change review and commits](development/workflow.md)
- [Governance CLI](development/tools.md)
- [Recoverable work](development/tasks.md)
- [C++ coding style](guidelines/cpp.md)

## Modules

[Common headers](../IsatroniaFrame/Isatronia/Common/IsatroniaCommon.h) collect exception and utility includes.

- [Framework and lifetimes](subsystems/framework/architecture.md)
- [Exceptions](subsystems/exceptions/architecture.md)
- [Window and message loop](subsystems/platform/architecture.md)
- [Rendering commands](subsystems/rendering/architecture.md)
- [Resource decoding](subsystems/resource/architecture.md)
- [Sprites and playback](subsystems/sprite/architecture.md)
- [Physics](subsystems/physics/architecture.md)
- [Internationalization](subsystems/i18n/architecture.md)
- [Demo applications](subsystems/demo/architecture.md)
