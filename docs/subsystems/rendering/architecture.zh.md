# 渲染

[English](architecture.md) | 中文

## 应用与后端

应用从 [App](../platform/architecture.zh.md) 借用 [IRenderingContext](../../../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h)。用 `nativeWindowHandle()` 获取宿主窗口句柄，用 `backendType() const` 获取当前 `BackendType`，用 `supports` 查询声明的能力。公共上下文接口和值类型不依赖具体后端、`ddraw.h` 或 `d3d12.h`。

`RenderingContext` 持有注入的后端，管理队列、公共校验、帧序号和对外结果。新增效果可修改 Rendering 和后端源码。前端可识别 `Crossfade` 等具体命令。后端通过内部接口 `IRenderBackend` 接收批次，负责设备资源、同步、绘制和呈现。后端指明是否由 `endFrame` 确认结果，返回实际调用时刻、结果及捕获的像素。消费或丢弃输入后不得继续持有借用的引用。

## 图像命令

每条已受理的图像命令按提交顺序占一个位置。目标矩形 `RECT` 和进度等参数按值入队。所有图像均借用至命令被消费或丢弃，期间须保持[观察指针](../framework/architecture.zh.md)有效，不得释放或搬移图像。

[RenderTypes.h](../../../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h) 中的单图命令 `RenderCommand2D` 适用以下模式和跳过规则。

- 默认模式 `Fixed` 从目标原点按原始尺寸绘制。
- `Repeat` 从目标原点平铺，边缘保留不完整的图块。
- `Stretch` 将一幅图像缩放至填满目标区域。

按目标边界裁剪时保持采样原点不变。图像为空或未加载、源尺寸无效、像素不足、平铺或拉伸区域为空时，跳过该命令并继续处理其余命令。跳过单条命令本身不会导致呈现失败。

## 帧接口

调用 `beginFrame()` 后，用 `submit(RenderCommand2D&&)` 提交单图，或提交[双图线性渐变](crossfade.zh.md)。用 `drawDebugText(x, y, text)` 提交叠加文字，再调用 `present()` 和 `endFrame()`。帧控制操作串行执行。`present` 原子地划定并取出当前批次，同时确定并发提交和回读请求的归属。图像和文字各自保持入队顺序。分界后接收的输入属于下一次尝试，结束当前批次时不得将其清除。

每个批次只消费或丢弃一次。未初始化、设备不可用或已停止时，呈现尝试立即失败。停止时清空待处理的图像、文字、请求和未取回的图像结果。恢复时不得重放已丢弃的工作。

DDraw 在 `beginFrame()` 中尝试锁定[呈现源](directdraw.zh.md#呈现与捕获)。若 `Lock` 失败，保留错误码供 `present()` 报告。

| 后端 | 在 `present` 中 | 在 `endFrame` 中 |
|---|---|---|
| D3D12 | 确认提前失败或垂直同步 `Present(1, 0)` 的结果 | 保留结果 |
| DDraw | 已停止、表面不可用或未锁定时立即失败，否则在锁定的表面上执行软件绘制 | 若持有锁则解锁。保留此前的失败，否则报告 `Unlock` 失败或窗口模式 `Blt`、全屏模式 `Flip` 的结果 |

## 时序

两个后端均可在 `endFrame` 后读取 `lastFrameTiming()`。初始 `FrameTimingRecord` 的 `frameIndex = 0`，状态为 `FramePresentStatus::NotPresented`，错误码为零。每次尝试递增一次逻辑帧号，失败也计数，最终确认不重复计数。成功记为 `Succeeded`，`__int32` 字段 `errorCode` 为零。失败记为 `Failed`，错误码为非零 `HRESULT`。

用 `Framework::Clock` 记录宿主时间。调用区间只覆盖实际呈现调用。若未发起调用，起止时刻均取失败时刻。保持 `prev.presentCallEndTime <= frameStartTime <= presentCallStartTime <= presentCallEndTime`。这些时间戳不估算物理扫描输出或发光时间。

## 可选回读

公共枚举 `enum class ReadbackRequestResult` 表示请求受理结果。通过 `IRenderingContext` 的以下两个操作回读。`FrameBufferFetch` 不表示支持 CPU 回读。

```cpp
[[nodiscard]] virtual ReadbackRequestResult requestNextFrameReadback() = 0;
[[nodiscard]] virtual bool takeLastReadback(ReadbackImage& out) = 0;
```

先检查上下文，再判断后端能力。按表中顺序返回首个匹配结果，不抛异常，也不等待 GPU。

| 请求时的条件 | 返回值 | 处理 |
|---|---|---|
| 未初始化、已停止或已知设备不可用 | `Unavailable` | 不登记请求 |
| 正常运行但不支持 CPU 回读 | `Unsupported` | 不登记请求 |
| 正常运行且支持 CPU 回读（D3D12 和 DDraw） | `Accepted` | 为下一次呈现尝试登记捕获 |

同一批次内请求幂等。回读保持可用时，重复调用均返回 `Accepted`，共享一次捕获和一份只能取回一次的结果。`present` 取出含回读请求的批次时，丢弃上一份未取回的结果。分界后的请求归入下一批次。未请求时不捕获，也不增加回读等待。

受理请求不保证获得像素。仅在捕获和呈现均成功后提供结果。仅捕获失败时保留呈现结果。捕获后呈现失败则丢弃像素。不得返回过期数据或自动重试。

取回成功时将共享的 `ReadbackImage` 转移至 `out`，即使并发读取也只能成功一次。图像包含 `width`、`height`、`rgbaPixels` 和本次尝试的逻辑帧号 `frameIndex`，帧号与交换链槽位无关。`rgbaPixels` 以 RGBA8 紧凑存储，按行自上而下排列，行内从左到右。没有可用结果时返回 `false`，保持 `out` 不变。

## 后端行为与能力

D3D12 声明 `HardwareAcceleration`、`AlphaBlending`、`ShaderSupport` 和 `D3D12Support`。DDraw 仅为[软件合成](directdraw.zh.md#直通-alpha)声明 `AlphaBlending`，其 `supports(HardwareAcceleration)` 返回 `false`。这些声明不能衡量硬件性能。

`D3D12Device` 持有设备、DXGI 交换链和调试层。`D3D12FrameRing` 管理逐帧分配器、围栏和延迟释放。`D3D12Renderer` 对单图使用直通 Alpha 混合，`Fixed` 和 `Repeat` 采用点采样，`Stretch` 采用线性过滤并钳制边缘。复用纹理缓存要求同一存活图像的 ID、版本、宽高一致。复用已释放的 ID 时不得复用旧像素。精灵管线在捕获和呈现前用 8×8 ASCII 图集绘制调试文字（`0x20`–`0x7E`，范围外显示方框），不依赖 GDI、Direct2D 或 DirectWrite。
