# 渲染

[English](architecture.md) | 中文

## 图像命令

[RenderTypes.h](../../../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h) 定义 `RenderCommand2D`。每条命令携带图像、目标矩形 `RECT` 和缩放模式。图像须保持有效，直到后端处理完该命令。观察指针的生命周期见[框架基础设施](../framework/architecture.zh.md)。

- 默认模式 `Fixed` 要求在目标原点按原始尺寸绘制。
- `Repeat` 要求在目标区域平铺图像。
- `Stretch` 要求将一幅图像缩放到填满目标区域。

## 帧接口

[IRenderingContext](../../../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h) 通过 `submit` 接收命令，通过 `present` 提交积压的命令进行显示。`beginFrame`、`endFrame` 和 `drawDebugText` 的默认实现不执行任何操作。上下文还提供原生窗口句柄和 `lastFrameTiming()`。

`RenderTypes.h` 定义 `FramePresentStatus`（`NotPresented`、`Succeeded`、`Failed`）和 `FrameTimingRecord`（`frameIndex`、`frameStartTime`、`presentCallStartTime`、`presentCallEndTime`、`status`、`errorCode`）。初始未呈现状态的 `frameIndex` 为 0，状态为 `FramePresentStatus::NotPresented`。`errorCode` 为 `__int32`（成功时为 `0`，失败时为 `HRESULT` 错误码）。这些时间戳使用 `Framework::Clock`（`steady_clock`）记录宿主软件 API 的调用时刻，而非物理显示扫描输出或光子发射时间。

记录会在每次呈现尝试时递增 `frameIndex`，保持单帧内（`frameStartTime <= presentCallStartTime <= presentCallEndTime`）和连续帧之间（`prev.presentCallEndTime <= next.frameStartTime`）的时间戳单调不减，并区分成功与失败的呈现。`D2DApp` 在 `present()` 期间记录结果（涵盖 `EndDraw` 或渲染目标不可用/已停止状态）。`DDApp` 在表面不可用、未锁定或已停止时于 `present()` 期间立即记录失败，并在 `endFrame()` 期间最终确定 `Unlock`、`Flip` 或 `Blt` 的成功或失败结果。

无论成功或失败，每次 `present()` 尝试都会消费或丢弃属于该帧的所有待处理 `RenderCommand2D` 命令和调试文本条目。`DDApp::endFrame()` 与 `stopRendering()` 同样会在失败或停止路径上丢弃待处理命令和调试文本，因此失败帧绝不会将过期的 `ObserverPtr<Image>` 命令泄漏到后续帧。

## 能力查询

用 `supports` 查询可选能力。[D2DApp](../../../IsatroniaFrame/Isatronia/Platform/D2DApp.h) 声明支持硬件加速和透明度混合，[DDApp](../../../IsatroniaFrame/Isatronia/Platform/DDApp.h) 未声明任何可选能力。查询结果来自后端声明，不能用于判断硬件实测性能。运行时选择规则见 [Windows 平台](../platform/architecture.zh.md)。
