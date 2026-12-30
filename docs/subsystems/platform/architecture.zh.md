# Windows 平台

[English](architecture.md) | 中文

## 窗口与消息循环

[App.cpp](../../../IsatroniaFrame/Isatronia/Platform/App.cpp) 注册窗口类，通过 `AppMainWndProc` 将 Win32 消息转交当前 `App`。

`FramePacer`（`IsatroniaFrame/Isatronia/Platform/FramePacer.h`）将帧调度与流逝时间计时（`Timer`）分离。应用通过 `App::setFrameRate(unsigned __int32)` 配置目标帧率，通过 `App::getFrameRate()` 查询并获取 `unsigned __int32`（默认 60 FPS，不固定于 60 Hz）。`App::setFrameRate(unsigned __int32)` 与 `FramePacer` 会拒绝零以及超过时钟可表达每秒 tick 数（`FramePacer::maxTargetFrameRate()`，例如纳秒级 `steady_clock` 上为 `1,000,000,000` Hz）的值，并抛出 `std::invalid_argument`。`App::getFramePacer` 暴露只读的调度器状态。

软件节流基于锚定到起点的精确有理数截止时间计算下一帧时刻，不承诺物理显示器刷新精度。超时采用**跳过错过帧（Skip Missed Frames）**语义：发生超时时，`FramePacer` 保留原始起点，并以 $O(1)$ 时间计算严格晚于当前时间的下一个截止时间，每次最多消费一帧，不突发补帧，也不改变调度相位。`overrunCount()` 统计超时事件次数，而非跳过的帧数。`resume()`、`reset()` 和 `setTargetFrameRate()` 各自独立地重新锚定起点。

`run` 优先分派待处理消息。消息队列为空、到达调度截止时间且应用未暂停时，循环调用 `update`。`WM_ACTIVATE` 和 `F2` 会在 `Timer` 与 `FramePacer` 之间同步暂停与恢复；恢复时绝不补播暂停期间的帧。按下 Escape 或销毁窗口会投递退出消息。

冒烟模式在首次更新完成后投递退出消息，不检查实际显示的像素。

## 后端选择

[RenderingBackend.cpp](../../../IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp) 接收 `--backend=` 和 `/backend=`，值不区分大小写。`IsBackendSupported` 和 `BuildFallbackChain` 将显式指定的 `d3d12` 和 `ddraw` 分别解析为 Direct3D 12 和 DirectDraw。默认或未知请求、`Auto`、已退役的 `d2d` 及不支持的 `opengl` 或 `gl` 均选择 DDraw。显式选择的受支持后端初始化失败时须报告错误，应用不得静默切换到其他后端。

## 应用生命周期

启动入口创建所选后端，通过[渲染上下文](../rendering/architecture.zh.md)注入统一的 `App`。`App` 持有窗口、消息循环和上下文。应用代码借用上下文来绘制和查询。只有启动装配需要知道具体后端。

1. 先创建窗口，再用句柄和客户区尺寸初始化设备资源。窗口或后端初始化失败时，释放已创建的资源，抛出指明失败步骤的 `std::runtime_error`，不进入消息循环。按[库级报错规则](../exceptions/architecture.zh.md#报错与终止)，窗口和后端在初始化、呈现等操作中均不得弹出对话框。
2. 将尺寸变化传给当前后端。D3D12 忽略尺寸为零或未改变的情况，调整交换链大小前等待已提交的工作完成。仅移动窗口不得触发 GPU 等待。同步或调整大小失败时停止渲染。
3. 退出或部分初始化失败时，停止提交，等待后台线程退出，消费或丢弃队列。先停止渲染，再销毁持有外部图像的派生类成员。销毁窗口前完成设备工作并释放后端资源。在[管理器析构](../memory/architecture.zh.md)前释放工厂和句柄。重新启动不得残留命令、回读或过期纹理。

## 窗口模式下的 DirectDraw

绘图和调试文字使用客户区坐标。客户区调整为非零尺寸后，[DirectDraw 呈现源](../rendering/directdraw.zh.md#呈现与捕获)须匹配新尺寸才能恢复绘制。忽略零尺寸。调整失败时停止渲染并丢弃待处理的工作。

窗口模式下，每次 `Blt` 都将当前客户区矩形映射到主表面的屏幕坐标，窗口仅移动而未改变大小时也一样。将输出限制在客户区可见范围内，包括 GDI 叠加文字。窗口部分移出屏幕或被遮挡时，保持源像素对齐。移动窗口不得使捕获的图像偏移或受到裁剪。

## 应用迁移

将基类 `DDApp` 或 `D3D12App` 改为 `App`，对应头文件换成 `Platform/App.h`。应用更新逻辑保留在同一个子类中。通过 [IsatroniaFramework.h](../../../IsatroniaFrame/Isatronia/IsatroniaFramework.h) 引入公共声明。命令提交、时序查询和回读均通过 `IRenderingContext` 完成。移除为使用 `ReadbackImage` 引入的 `D3D12Renderer.h` 依赖。设备诊断留在后端专用代码中。
