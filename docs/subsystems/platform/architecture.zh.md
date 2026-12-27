# Windows 平台

[English](architecture.md) | 中文

## 窗口与消息循环

[App.cpp](../../../IsatroniaFrame/Isatronia/Platform/App.cpp) 注册窗口类，通过 `AppMainWndProc` 将 Win32 消息转交当前 `App`。窗口初始化失败会抛出 `std::runtime_error`。

`FramePacer`（`IsatroniaFrame/Isatronia/Platform/FramePacer.h`）将帧调度与流逝时间计时（`Timer`）分离。应用通过 `App::setFrameRate(unsigned __int32)` 配置目标帧率，通过 `App::getFrameRate()` 查询并获取 `unsigned __int32`（默认 60 FPS，不固定于 60 Hz）。`App::setFrameRate(unsigned __int32)` 与 `FramePacer` 会拒绝零以及超过时钟可表达每秒 tick 数（`FramePacer::maxTargetFrameRate()`，例如纳秒级 `steady_clock` 上为 `1,000,000,000` Hz）的值，并抛出 `std::invalid_argument`。`App::getFramePacer` 暴露只读的调度器状态。

软件节流基于锚定到起点的精确有理数截止时间计算下一帧时刻，不承诺物理显示器刷新精度。超时采用**跳过错过帧（Skip Missed Frames）**语义：发生超时时，`FramePacer` 保留原始起点，并以 $O(1)$ 时间计算严格晚于当前时间的下一个截止时间，每次最多消费一帧，不突发补帧，也不改变调度相位。`overrunCount()` 统计超时事件次数，而非跳过的帧数。`resume()`、`reset()` 和 `setTargetFrameRate()` 各自独立地重新锚定起点。

`run` 优先分派待处理消息。消息队列为空、到达调度截止时间且应用未暂停时，循环调用 `update`。`WM_ACTIVATE` 和 `F2` 会在 `Timer` 与 `FramePacer` 之间同步暂停与恢复；恢复时绝不补播暂停期间的帧。按下 Escape 或销毁窗口会投递退出消息。

冒烟模式在首次更新完成后投递退出消息，不检查实际显示的像素。

## 后端选择

[RenderingBackend.cpp](../../../IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp) 接受 `--backend=` 和 `/backend=`，参数值不区分大小写。显式指定 `d3d12` 和 `ddraw` 会分别解析为 Direct3D 12 和 DirectDraw。Direct2D（`D2DApp`）已在 `NVIDIA GeForce RTX 2070` 完成硬件一致性验证（`G03`，提交 `b54c3a8`）后退役。

`IsBackendSupported` 与 `BuildFallbackChain` 为非显式请求（`Auto`）、已退役请求（旧版 `--backend=d2d`）、不受支持的请求（`OpenGL`）以及未知请求构成可扩展的回退链；目前这些请求均回退到 `DDraw`，为未来的 `D3D12 -> OpenGL -> DDraw` 回退链预留空间。当显式指定的受支持后端（`d3d12` 或 `ddraw`）初始化失败时，应用会明确报错失败，且不得静默回退到其他后端。

`D3D12App`（`IsatroniaFrame/Isatronia/Platform/D3D12App.h`）管理 Win32 窗口，并通过 `D3D12Device` 与渲染管线驱动交换链生命周期、垂直同步呈现、窗口尺寸调整与销毁。初始化失败时，`D3D12App::initialize()` 会清理已创建的局部资源并抛出 `std::runtime_error`，且不弹出模态对话框。

调用方可用的操作和能力见[渲染接口](../rendering/architecture.zh.md)。
