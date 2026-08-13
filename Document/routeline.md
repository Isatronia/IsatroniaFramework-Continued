# IsatroniaFrame 长期演进路线计划

_文档版本：1.0 - 2026-08-10_
_状态：已评审，可作为实施基线_
_关联文档：《系统模块结构与职责说明.md》_

## 1. 概述与目标

### 1.1 项目定位

IsatroniaFrame 是一个基于 C++20 的 2D 游戏引擎框架，当前面向 Windows 平台，默认渲染后端为 DirectDraw 7（DirectX 7）。引擎已经具备对象池内存管理、2D 物理、精灵动画、资源管理与国际化等基础设施，并附带 Demo 项目展示引擎能力。

### 1.2 演进目标

1. 建立稳定的多后端渲染抽象，游戏层只依赖 `Isatronia::Rendering::IRenderingContext`。
2. 提供 D3D12 后端，作为现代 Windows 的首选渲染路径，第一版聚焦 2D 精灵批处理。
3. 提供 OpenGL 后端，先覆盖 Windows/WGL，以 OpenGL 3.3 Core 为最低兼容目标。
4. 长期保留 DirectDraw 7 为可选兼容后端，覆盖 D3D12/OpenGL 无法满足的老设备场景，并规划 Windows XP 部署路径。
5. 补齐输入、音频、资源加载、序列化与自动化测试等基础能力，再按优先级演进 ECS、工具链等远期方向。

### 1.3 当前版本不承诺

- D3D12 第一版不实现 3D 渲染、Render Graph 或完整材质系统。
- OpenGL 第一版不引入 GLFW/SDL，不承诺跨平台窗口。
- 当前工具链（VS v143、Windows SDK 10.0、C++20）不能直接产出 Windows XP 可运行程序；XP 支持属于后续 Legacy 构建里程碑。

## 2. 当前架构与现状

### 2.1 技术基线

| 项目 | 当前值 |
|---|---|
| 语言标准 | C++20 |
| 编译器 | Visual Studio 2022，PlatformToolset v143 |
| Windows SDK | 10.0 |
| 目标平台 | Win32 / x64 |
| 默认渲染后端 | DirectDraw 7（DDApp） |
| 数学库 | DirectXMath（物理层使用 XMFLOAT2） |
| 错误诊断 | libs/dxerr.h、dxerr.cpp |
| 字符集 | Unicode，x64 工程启用 /utf-8 |

### 2.2 模块结构

引擎模块沿用现有划分：Framework（对象池、计时、线程与工具）、Platform（App/DDApp/D2DApp）、Rendering（渲染抽象）、Resource（Image/Animation 加载）、Physics（2D 物理与四叉树）、Sprite（精灵动画）、I18n、Exceptions、Demo 与 Main.cpp。详细职责以《系统模块结构与职责说明.md》为准。

### 2.3 渲染层现状

- DirectDraw 7 是当前默认后端：`DDApp` 实现 `IRenderingContext`，提供双缓冲交换、渲染命令队列、Fixed/Repeat/Stretch 三种绘制模式、clipper 裁剪与像素级读写。
- 渲染抽象已经建立：`RenderCommand2D` 只包含 `ObserverPtr<Image>`、目标矩形与 `ScaleMode`，不依赖平台头文件；`IRenderingContext` 提供 `submit`、`present`、`nativeWindowHandle` 与 `supports`。
- `BackendCapability` 已经预留 `D3D12Support` 等能力位，`IRenderingContext` 头注释也预留了 `D3DApp` 扩展点。
- 工作区中存在未提交的 D2D 后端（`D2DApp`）：已实现 bitmap 缓存、WIC/DWrite 初始化、目标重建与三种绘制模式，但尚未接入可运行示例，也未作为默认后端。
- Demo 的 `Stage` 与 `GameObjectSprite` 已经通过 `IRenderingContext` 提交渲染命令，说明游戏层具备后端无关的基础。

### 2.4 已知耦合点

| 位置 | 问题 | 处理阶段 |
|---|---|---|
| Main.cpp | `TestApp::Update` 直接调用 `mlpDDSurefacePrimary->Lock/Unlock/GetDC/ReleaseDC` 输出调试文字 | Phase 0 |
| Sprite.h | 直接 `#include "DDApp.h"`，精灵层耦合平台后端 | Phase 0 |
| DDApp.h / D2DApp.h | 保留 `PixelPlotMode`、`RenderingTarget`、`D2DPixelPlotMode`、`D2DRenderingTarget` 兼容别名，源码注释标注后续移除 | Phase 0 |
| App.h | `CreatCommandObjects()`、`FlushCommandQueue()` 仍是空实现，疑似保留 D3D12 教程骨架 | Phase 1 按需实现或移除 |
| IsatroniaDemoProject | `DemoApp` 直接继承 `DDApp`，模板示例仍耦合默认后端 | Phase 0 |

### 2.5 平台与工具链现状

- 仓库中未发现 XP 相关配置：无 `_WIN32_WINNT`、`WINVER`、`NTDDI_VERSION`、`0x0501`、`v141_xp`/`v140_xp`、SDK 7.1A 等痕迹。
- 两个 vcxproj 均使用 `WindowsTargetPlatformVersion 10.0`、`PlatformToolset v143`、`stdcpp20`。
- DirectDraw 相关代码集中在 `IsatroniaFrame/Isatronia/Platform/DDApp.h/cpp`，通过 `ddraw.h`、`ddraw.lib`、`dxguid.lib` 接入，属于渲染基础设施的一部分。

## 3. 演进原则

1. 游戏层不感知具体后端：`Stage`、`GameObjectSprite` 与未来系统只面向 `IRenderingContext`。
2. 渲染类型保持平台中立：`RenderCommand2D` 不得包含 DDraw/D2D/D3D12/OpenGL 类型。
3. 资源层保持 CPU 像素缓冲：`Image` 继续保存 RGBA 数据，由各后端负责上传与缓存（D2D bitmap、D3D12 texture、GL texture）。
4. 后端可共存、可替换、可运行时选择；新后端必须与既有后端保持视觉一致。
5. DDraw 长期保留为可选兼容后端，不做删除处理；现代构建与 Legacy 构建按需分离。
6. 新文档使用 UTF-8 与 CRLF，代码与文档同步更新。

## 4. Phase 0：渲染抽象收尾

### 4.1 目标

让所有后端完整走 `IRenderingContext`，并具备运行时后端选择能力。

### 4.2 变更内容

- 新增 `Rendering::BackendType`（`DDraw`、`D2D`、`D3D12`、`OpenGL`、`Auto`），通过命令行参数或应用配置选择；过渡期默认 `Auto` 回退 DDraw，D3D12 稳定后默认 D3D12。
- 将 `D2DApp` 接入可运行示例（示例 App 或 `TestApp` 的可选基类），验证 D2D 与 DDraw 视觉一致。
- 解除 `Sprite.h` 对 `DDApp.h` 的依赖：`Sprite` 只使用 `Rendering::ScaleMode`。
- 将调试文字输出从 DDraw 表面调用中抽出：`IRenderingContext` 增加默认空实现的调试文字接口，DDraw/D2D 立即实现，D3D12/OpenGL 在其对应 Phase 实现。
- 移除 `PixelPlotMode`、`RenderingTarget`、`D2DPixelPlotMode`、`D2DRenderingTarget` 兼容别名，统一使用 `Rendering` 命名空间类型。
- `IsatroniaDemoProject` 模板改为使用默认后端选择，不再硬编码 `DDApp`。
- 为每个后端建立启动冒烟测试：初始化、渲染一帧、退出。

### 4.3 验收标准

- 除平台层自身外，不再有源码因类型需要包含 `DDApp.h`。
- 同一 Demo 在 DDraw 与 D2D 下画面一致。
- 切换后端不需要修改游戏层代码。

## 5. Phase 1：D3D12 后端

### 5.1 目标与范围

新增 `D3D12App : App, IRenderingContext`，第一版只做 2D 精灵批处理，对齐 `RenderCommand2D` 的 Fixed/Repeat/Stretch 三种模式。

### 5.2 关键设计

- 设备与调试：创建 `ID3D12Device`，Debug 构建启用 D3D12 调试层与 GPU 验证；以 Feature Level 11.0/11.1 起步。
- 交换链：DXGI 双缓冲 `FLIP_DISCARD`，处理 `WM_SIZE` 与全屏切换。
- 命令流：每帧复用 command allocator 与 command list，使用 fence 完成 CPU/GPU 同步。
- 纹理上传：`Image` 的 CPU RGBA 数据经上传堆拷贝到默认堆纹理，按 Image ID 缓存。
- 批处理：单个根签名加精灵 PSO，动态顶点缓冲或实例化绘制，HLSL shader 输出预乘 alpha。
- 能力声明：`supports` 返回 `HardwareAcceleration`、`AlphaBlending`、`ShaderSupport`、`D3D12Support`。
- 错误处理：复用 `libs/dxerr` 输出 HRESULT 文本。

### 5.3 验收标准

- Demo 在 D3D12 下与 DDraw/D2D 视觉一致，三种缩放模式行为一致。
- 窗口缩放、全屏切换、最小化恢复后不崩溃、不泄漏。
- Debug 构建下 D3D12 调试层无错误报告。
- 在目标机器（RTX 2070）记录并对比各后端帧时间基线。

## 6. Phase 2：OpenGL 后端

### 6.1 目标与范围

新增 `GLApp : App, IRenderingContext`，Windows 上通过 WGL 复用现有 HWND，不引入 GLFW/SDL；以 OpenGL 3.3 Core 为最低目标，GLSL 330。

### 6.2 关键设计

- 上下文：WGL 像素格式、双缓冲与 `MakeCurrent`；显式选择 Core Profile。
- 加载器：使用 GLAD（或等价加载器）生成 3.3 Core 入口，不依赖静态链接旧版 OpenGL 函数。
- 纹理：`Image` RGBA 上传为 `GL_TEXTURE_2D`/`GL_RGBA8`，按 Image ID 缓存。
- 绘制：VAO/VBO 批量绘制四边形，GLSL shader 使用正交投影匹配像素坐标。
- 缩放模式：与 D2D/D3D12 对齐实现 Fixed/Repeat/Stretch。
- 能力声明：`HardwareAcceleration`、`AlphaBlending`、`ShaderSupport`；按驱动能力声明 `MSAA`。

### 6.3 验收标准

- Demo 在 OpenGL 下与其余后端视觉一致。
- 在仅支持 3.3 Core 的环境可运行。
- 窗口缩放后渲染正确，上下文销毁与重建无泄漏。

## 7. Phase 3：DDraw 长期保留与 Legacy 构建

### 7.1 DDraw 定位

DDraw 不做退役处理，长期作为可选兼容后端存在，用于以下场景：

- 老设备、老显卡或驱动不支持 D3D12/OpenGL 3.3 的机器。
- Windows XP 等老系统的部署路径（配合 Legacy 构建）。
- 现代构建中作为 `Auto` 回退后端之一。

### 7.2 现代构建

- DDraw 源码继续保留并参与可选编译，运行时通过 `BackendType::DDraw` 选择。
- 默认后端顺序：过渡期 `DDraw`，D3D12 稳定后 `D3D12`，运行时可通过参数切换。
- 若需要缩小发布体积，提供构建宏或独立配置排除 DDraw，但默认现代构建保留。

### 7.3 Legacy 构建与 Windows XP

- 当前 v143/SDK 10.0/C++20 无法直接产出 XP 可运行程序，真实 XP 支持需要新增 Legacy 构建配置（例如 v141_xp/v142_xp 工具集与兼容 SDK），或维护独立 Legacy 分支。
- Legacy 路径只启用 DDraw 后端，关闭 D3D12、OpenGL 与仅 Windows 10+ 的依赖。
- Legacy 路径需要控制 C++ 标准、STL 运行时与 Windows API 使用范围，必要时提供轻量化实现。
- 验证环境建议为 Windows XP SP3 虚拟机 + DirectX 7。

### 7.4 验收标准

- 现代构建中 DDraw 可运行时切换，Demo 正常。
- Legacy 构建文档完整，能在目标 XP 环境运行 Demo。
- 文档记录构建命令、工具链与已知限制。

## 8. 其他演进方向讨论

### 8.1 基础能力优先（P0/P1）

| 方向 | 现状缺口 | 建议方案 | 优先级 |
|---|---|---|---|
| 输入系统 | 仅键盘消息经 Stage 回调分发，无统一鼠标/手柄抽象 | `InputDevice` 抽象、事件队列、按键/动作映射 | P0 |
| 音频 | 无音频模块 | 引入 miniaudio/XAudio2/OpenAL，新增 Sound 资源类型 | P0 |
| 自动化测试与 CI | 无测试工程 | 核心模块单元测试（MemoryBlock、Physics、解析器）+ 各后端冒烟测试 + Windows CI | P0 |
| 资源格式与异步加载 | BitmapLoader 仅支持 BMP，文本 sprite 描述较简陋 | WIC/stb_image 支持 PNG/JPEG、图集、JSON/TOML 元数据、Job 异步加载 | P1 |
| 场景序列化 | Stage 完全内存构建 | 场景文件格式、save/load、与资源生命周期解耦 | P1 |

### 8.2 远期候选（P2/P3）

| 方向 | 说明 |
|---|---|
| ECS / 场景图 | 在 MemoryBlock 与对象池之上抽象实体与组件，支持批量更新与场景组织 |
| 摄像机与视口 | 目前摄像机只是 POINT 偏移，演进为 Camera2D（位置、缩放、视口、图层） |
| UI | 工具类 UI 可用 ImGui；游戏内 UI 建议引擎原生 2D 控件 |
| 脚本 | Lua（sol2）或 C++ 模块热重载，降低玩法迭代成本 |
| 编辑器与热重载 | 精灵、动画、关卡编辑；资源热重载与增量打包 |
| 性能分析 | 渲染统计、CPU/GPU 帧时间、绘制批次与纹理内存统计 |
| 打包发布 | 资源打包、增量更新、安装器 |
| 跨平台 | 窗口层抽象后引入 SDL/GLFW，利用 OpenGL 后端覆盖 Linux/macOS |
| 网络 | 多人同步、状态回放与预测补偿 |

### 8.3 优先级建议

- P0：输入系统、音频、自动化测试与 CI。
- P1：资源格式与异步加载、场景序列化。
- P2：ECS/场景图、摄像机视口、UI、脚本。
- P3：编辑器与热重载、性能分析、打包发布、跨平台、网络。

排序依据：P0 与当前架构耦合最小且收益最快；P1 依赖资源层成熟；P2 需要稳定的实体与场景模型；P3 面向生产流程与更大规模工程。

## 9. 里程碑与验收

| 里程碑 | 内容 | 验收标准 |
|---|---|---|
| M0 | 渲染抽象收尾 | DDraw/D2D 可切换，无 DDraw 直接依赖，画面一致 |
| M1 | D3D12 2D 后端 | Demo 与既有后端视觉一致，调试层无错误 |
| M2 | OpenGL 3.3 后端 | Demo 与既有后端视觉一致，WGL 生命周期正确 |
| M3 | DDraw 兼容固化 | DDraw 可选后端常驻，Legacy 构建文档化并完成 XP 验证 |
| M4 | 基础能力补齐 | 输入、音频、测试与 CI 落地 |
| M5 | 远期能力 | 按 P2/P3 优先级逐个立项评估 |

## 10. 风险与依赖

- D3D12 的资源状态管理与围栏同步复杂度较高，Debug 层验证必须纳入每个提交。
- OpenGL 驱动差异较大，需要在 3.3 最低目标与 4.x 可选特性之间做明确分层。
- XP Legacy 构建与 C++20 技术栈冲突，需要独立工具链、构建配置或分支，避免污染现代代码。
- DDraw 在现代 Windows 与虚拟化环境的行为需要持续验证。
- 渲染命令队列的线程安全、COM 生命周期与后端切换时机需要统一约定。
- 路线文档与代码实现必须同步更新，避免出现文档描述过期。

## 11. 附录：关键文件映射

| 路径 | 作用 |
|---|---|
| IsatroniaFrame/Isatronia/Rendering/ | 渲染抽象与平台中立类型 |
| IsatroniaFrame/Isatronia/Platform/DDApp.h/cpp | DirectDraw 7 兼容后端 |
| IsatroniaFrame/Isatronia/Platform/D2DApp.h/cpp | Direct2D 后端（工作区 WIP） |
| IsatroniaFrame/Isatronia/Platform/App.h/cpp | 窗口、消息循环与应用骨架 |
| IsatroniaFrame/Isatronia/Sprite/Sprite.h | 精灵层，Phase 0 解除 DDApp 依赖 |
| Main.cpp | 应用入口，Phase 0 移除 DDraw 直接调用 |
| IsatroniaFrame/IsatroniaFrame.vcxproj | 引擎工程配置 |
| IsatroniaDemoProject/ | 外部示例模板 |
| libs/dxerr.h/cpp | HRESULT 错误文本 |
| Document/系统模块结构与职责说明.md | 现有架构说明 |
