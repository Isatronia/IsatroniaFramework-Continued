# IsatroniaFrame

[English](architecture.md) | 中文

这个 Windows 2D 引擎将 `IsatroniaFrame` 构建为静态库，与可运行的演示程序和测试分开。根目录的 `CMakeLists.txt` 和 `CMakePresets.json` 定义目标边界，[框架头文件](../IsatroniaFrame/Isatronia/IsatroniaFramework.h)提供集成入口。

## 开发

- [构建与验证](development/build.zh.md)
- [测试契约](development/testing.zh.md)
- [文档规则](guidelines/documentation.zh.md)
- [变更审查与提交](development/workflow.zh.md)
- [治理命令行](development/tools.zh.md)
- [可恢复的任务](development/tasks.zh.md)
- [C++ 编码规范](guidelines/cpp.zh.md)

## 模块

[公共头文件](../IsatroniaFrame/Isatronia/Common/IsatroniaCommon.h)汇集异常和工具头文件。

- [框架与生命周期](subsystems/framework/architecture.zh.md)
- [对象生命周期与工厂](subsystems/memory/architecture.zh.md)
- [异常](subsystems/exceptions/architecture.zh.md)
- [窗口和消息循环](subsystems/platform/architecture.zh.md)
- [渲染命令](subsystems/rendering/architecture.zh.md)
- [资源解码](subsystems/resource/architecture.zh.md)
- [资源调用方迁移](subsystems/resource/migration.zh.md)
- [精灵与播放](subsystems/sprite/architecture.zh.md)
- [物理](subsystems/physics/architecture.zh.md)
- [国际化](subsystems/i18n/architecture.zh.md)
- [演示程序](subsystems/demo/architecture.zh.md)
