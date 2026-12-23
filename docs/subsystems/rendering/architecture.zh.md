# 渲染

[English](architecture.md) | 中文

## 图像命令

[RenderTypes.h](../../../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h) 定义 `RenderCommand2D`。每条命令携带图像、目标矩形 `RECT` 和缩放模式。图像须保持有效，直到后端处理完该命令。观察指针的生命周期见[框架基础设施](../framework/architecture.zh.md)。

- 默认模式 `Fixed` 要求在目标原点按原始尺寸绘制。
- `Repeat` 要求在目标区域平铺图像。
- `Stretch` 要求将一幅图像缩放到填满目标区域。

## 帧接口

[IRenderingContext](../../../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h) 通过 `submit` 接收命令，通过 `present` 提交积压的命令进行显示。`beginFrame`、`endFrame` 和 `drawDebugText` 的默认实现不执行任何操作。上下文还提供原生窗口句柄。

## 能力查询

用 `supports` 查询可选能力。[D2DApp](../../../IsatroniaFrame/Isatronia/Platform/D2DApp.h) 声明支持硬件加速和透明度混合，[DDApp](../../../IsatroniaFrame/Isatronia/Platform/DDApp.h) 未声明任何可选能力。查询结果来自后端声明，不能用于判断硬件实测性能。运行时选择规则见 [Windows 平台](../platform/architecture.zh.md)。
