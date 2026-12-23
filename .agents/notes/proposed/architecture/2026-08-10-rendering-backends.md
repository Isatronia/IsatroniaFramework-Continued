# Rendering alternatives

The roadmap at `b098a6b:Document/routeline.md` explored how to improve sprite throughput without tying game objects to a graphics API. The open question is whether the cost of another backend is justified by a measurable gain or a deployment requirement.

One option is a Direct3D 12 prototype limited to 2D sprite batching. Another is a Windows WGL prototype targeting OpenGL 3.3 Core. A separate legacy build was proposed to isolate older toolchains from modern development.

Before choosing, compare the same scene across candidate backends. Record visual differences, frame times, startup failures and the cost of maintaining additional build configurations. Treat support for older operating systems as a separate compatibility decision.

See the [rendering contract](../../../../docs/subsystems/rendering/architecture.md) and [runtime selection](../../../../docs/subsystems/platform/architecture.md) for shipping behavior.
