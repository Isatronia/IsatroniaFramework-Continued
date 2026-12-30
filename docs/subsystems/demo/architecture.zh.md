# 演示程序

[English](architecture.md) | 中文

## 可执行应用

`IsatroniaDemoProject` 构建为链接 `IsatroniaFrame` 静态库的 `WIN32` 应用程序。它是默认的 Visual Studio 启动项目，调试器工作目录为 `IsatroniaDemoProject/`。

[WinMain](../../../IsatroniaDemoProject/Code/Main.cpp) 按[平台选择规则](../platform/architecture.zh.md)将所选后端注入统一的 `DemoApp`（继承自 `App`），初始化后返回消息循环的结果。[DemoApp](../../../IsatroniaDemoProject/Code/Windows/DemoApp.cpp) 通过 [IRenderingContext](../rendering/architecture.zh.md) 绘制和请求回读，无需后端模板参数、类型判断或向下转型。

演示程序在内存中生成一幅 64 × 64 的深浅蓝色棋盘图，每格为 8 × 8 像素。每次更新以 `Repeat` 模式提交图块，平铺整个客户区。[图块](../resource/architecture.zh.md)无效或未加载时跳过该次提交，继续执行本帧。去掉 `--smoke-test` 可交互检查调整窗口大小后的覆盖情况和输入。交互模式下，启动或消息循环的异常仅由 `WinMain` 提示一次“Demo failed to start.”并返回 1。

## 冒烟测试

分别用 `--backend=d3d12` 和 `--backend=ddraw` 运行 `--smoke-test`。在 `--asset-root=<directory>` 指定的目录下提供[必需资源](../../development/build.zh.md)。未指定时，若工作目录包含 `rcs/` 则使用工作目录，否则使用上级目录。资源根目录仅用于定位直接输入，配置内的[相对路径](../sprite/architecture.zh.md)仍从工作目录解析。输入缺失或无效时，报告对应路径并失败。冒烟模式下发生任何错误（包括窗口或后端初始化失败）时，`WinMain` 输出诊断并返回 1，不弹出对话框，也不等待输入。

在图块上方的 (16, 16) 绘制真实精灵的 `idle` 帧。检查本次尝试的[回读请求结果](../rendering/architecture.zh.md#可选回读)。每次呈现都须在 `endFrame` 后确认成功。

- `Accepted` 要求取回帧号匹配的图像。选中的不透明精灵像素须在图像范围内且颜色与两种图块颜色均不同。缺少图像或任一检查失败，冒烟测试即失败。
- 仅 `Unsupported` 允许跳过像素检查。报告须注明输出仅检查了呈现状态。
- `Unavailable` 时冒烟测试失败，报告上下文不可用。

呈现成功无法证明精灵已绘制。排除图块颜色也无法识别错误纹理。报告 [System 覆盖范围](../../development/testing.zh.md)时须记录这些局限。
