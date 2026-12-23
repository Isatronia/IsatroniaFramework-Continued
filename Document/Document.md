
# IsatroniaFrame 系统模块结构与职责说明

_文档版本：1.0 - 2026-07-19_

---

## 项目概述

IsatroniaFrame 是一个基于 C++ 和 DirectDraw（DirectX 7）的 2D 游戏引擎框架，面向 Windows 平台。它提供了一套完整的内存管理、物理模拟、资源加载、精灵渲染和国际化基础设施，并附带一个 Demo 游戏来展示引擎能力。

项目入口为 `Main.cpp`，通过 `TestApp`（继承自 `DDApp`）完成引擎初始化、全局资源配置、游戏循环调度和窗口消息处理。

---

## 模块总览

| 模块路径 | 命名空间 | 核心职责 |
|---|---|---|
| `IsatroniaFrame/Isatronia/Framework/` | `Isatronia::Framework` | 通用工具、定时器、内存管理基础设施 |
| `IsatroniaFrame/Isatronia/Platform/` | `Isatronia::Windows` | Windows 应用框架与 DirectDraw 渲染 |
| `IsatroniaFrame/Isatronia/Resource/` | `Isatronia::Resource` | 资源基类、图像/动画加载与管理 |
| `IsatroniaFrame/Isatronia/Physics/` | `Isatronia::Physics` | 2D 物理引擎（碰撞检测、刚体、空间划分） |
| `IsatroniaFrame/Isatronia/Sprite/` | `Isatronia::Sprite` | 精灵封装（动画索引、渲染模式） |
| `IsatroniaFrame/Isatronia/I18n/` | `Isatronia::I18N` | 国际化（本地化字典与语言配置） |
| `IsatroniaFrame/Isatronia/Exceptions/` | `Isatronia::Exception` | 异常体系（基础异常、运行时异常、图片异常） |
| `IsatroniaFrame/Isatronia/Common/` | — | 聚合头文件，统一引入常用异常和工具 |
| `IsatroniaFrame/Demo/` | 全局命名空间 | Demo 游戏逻辑（GameObjectSprite、Stage、场景管理） |
| `Main.cpp` | 全局 / `TestApp` | 应用入口、全局初始化与游戏主循环 |
| `IsatroniaDemoProject/` | — | 外部演示项目（空壳，展示引擎集成方式） |
| `test/` | — | 控制台测试工程，验证 AseLoader 与 Sprite 的 .ase 接入 |

---

## 模块详细说明

### 1. Framework（`Isatronia::Framework`）— 核心基础设施

这是引擎的运行时骨架，提供所有高层功能模块所依赖的基础设施。

**MemoryBlock\<T\>**
基于连续内存向量的对象池，以 ID 索引实现 O(1) 分配与释放。支持自动扩容、碎片整理（reorder）和读写锁保护。所有资源类型均通过此块来管理生命周期。

**ObserverPtr\<T\>**
非拥有型观察指针，携带有效性（valid/expire）标记，避免悬挂指针。以 `obs_ptr\<T\>` 作为简写别名。可用于 `shared_ptr` 和 `unique_ptr` 的构造。

**ResourceLoader\<T\>**
抽象资源加载器接口。子类只需实现 `load(path)`，返回 `(ID, T&)` 对。

**IFResourceFactory\<T\>**
按类型单例化的资源工厂，内部持有 `MemoryBlock<T>` 和一个 loader。提供 `alloc`、`load`、`get`、`release`、`resize`、`clear` 等完整操作。

**IFMemoryCore**
全局单例的内存核心，按 `std::type_index` 注册和管理所有类型工厂。通过 `registerFactory` 和 `getFactory` 对外暴露。

**IFResourceManager\<T\>**
静态外观类，统一封装 `IFMemoryCore::getInstance()` 到 `IFResourceFactory<T>` 的全部接口。例如 `ImageManager`、`AnimationManager`、`PA2DManager`、`AABBManager` 等均通过此模板生成。

**Timer**
基于 Windows 高精度性能计数器（`QueryPerformanceCounter`）的计时器，支持暂停/恢复、帧间隔计算与 DeltaTime 统计。

**Job**
C++20 `jthread` 的轻量包装，提供 `AddJob` 模板函数用于提交可调用对象到线程池。

**Coroutine**
C++20 协程设施占位（`#include <coroutine>`），当前命名空间为空。

**Utils**
通用工具集，包括：字符串切分（`splitKeyValue`、`splitString`、`strip`）、大小写转换、宽窄字符转换（`WStringToString`）、`IFRect`（矩形封装 + 消息存储）、`StaticConfig`（全局静态配置单例）、像素信息提取（`getRGBAInfoInImageBuffer`）。

**Macro**
COM 对象释放宏（`ReleaseCOM`）、DirectX 初始化检测宏（`DXInit_s`）、16/32 bit 颜色通道宏、错误弹窗宏（`__POSTERR`）。

---

### 2. Platform（`Isatronia::Windows`）— 平台抽象与渲染

**App** — 抽象应用基类
- 创建和管理 Windows 主窗口
- 处理消息循环（`Run`、`MsgProc`）
- 定义虚函数契约：`Initialize`、`Update`、`Draw`、`OnResize`，以及鼠标事件回调（`OnMouseDown/Up/Move`）
- 持有 `Timer` 实例用于帧计时
- 提供帧率设置与宽高比计算

**DDApp** — DirectDraw 7 渲染实现（继承 App）
- 初始化 DirectDraw 对象与表面（主表面、后备缓冲区）
- **双缓冲交换链**（`SwapChainBufferCount = 2`）
- **渲染目标队列系统**：通过 `submitRenderTask(RenderingTarget&&)` 提交待渲染内容，`startRendering` 一次性处理所有待渲染项
- 支持三种像素绘制模式：
  - `Fixed` — 原大小绘制
  - `Repeat` — 平铺
  - `Stretch` — 拉伸
- 使用 `LPDIRECTDRAWCLIPPER` 进行裁剪，支持裁剪区域队列
- 像素级操作：`PlotPixel`（写入）和 `GetPixelRGB`（读取）
- 窗口全屏状态支持（`mFullScreenState`）

**RenderingTarget**
渲染描述结构体，包含：目标 Image 的观察指针、目标区域矩形（RECT）、绘制模式枚举。`submitRenderTask` 提交的渲染项即此类型。

**PixelPlotMode**
枚举，控制图像渲染时的缩放/平铺行为（Fixed、Repeat、Stretch）。

---

### 3. Resource（`Isatronia::Resource`）— 资源管理

**Resource**
抽象资源基类。包含资源 ID（`mResourceID`）、名称（`mResourceName`）、类型枚举（`ResourceType`：none/string/image/sound/animation/mesh）。提供 `initialize`、`finalize`、`setId` 约定。

**Image** — 图像资源（继承 Resource）
- 以 `std::vector<RGBAInfo>` 存储像素数据
- 提供像素级读写（`getPixelRGBA`、`setPixel`）
- 获取图像信息（大小、位深、色彩深度）、获取渲染矩形
- 通过 `ImageLoader` 的子类（如 `BitmapLoader`）加载
- `ImageManager` 为 `IFResourceManager<Image>` 的类型别名

**ImageInfo**
图像元数据，包含尺寸（`POINT mSize`）、位计数（`mBitCnt`）、色彩深度（`mColorDepth`）、是否为 RGBA（`mRGBA`）。

**BitmapLoader**
`ImageLoader` 的实现子类，负责从磁盘加载 `.bmp` 文件，解析 `BITMAPFILEHEADER` 和 `BITMAPINFOHEADER`，将像素数据填入 `Image` 实例。

**AseLoader**
- 解析 Aseprite v1.3 `.ase/.aseprite` 文件，读取头部、帧、Layer、Cel、Palette、Tags chunk。
- 支持 32-bit RGBA 与 8-bit indexed 颜色深度，支持 raw、linked、compressed cel，并按图层顺序执行 normal alpha 混合。
- 压缩 cel 使用自包含的 zlib/DEFLATE inflate 实现，覆盖 stored、fixed、dynamic Huffman 块，不依赖外部压缩库。
- 支持通过 `AseLoadOptions` 配置透明键；未配置时不转换，配置后按完整 RGBA 精确匹配。`TransparentKeyRGB=#RRGGBBAA` 可经 `.ifsprite` 传入，也可对 BMP/ifclip 动画应用。16-bit grayscale 与 tilemap cel 明确抛出异常。
**Animation** — 动画资源（继承 Resource）
- 持有一系列 Image ID 构成动画剪辑（`mAnimClip`：`std::vector<size_t>`）
- 内置 `Timer` 驱动帧切换
- `getCurrentImage` 根据时间返回当前帧对应的 Image
- `AnimationManager` 为 `IFResourceManager<Animation>` 的类型别名

**RGBInfo / RGBAInfo**
颜色数据结构。`RGBInfo` 含 r、g、b 三个 `UCHAR`；`RGBAInfo` 继承之并增加 a（alpha）通道。

---

### 4. Physics（`Isatronia::Physics`）— 2D 物理引擎

**IFAABB2D** — 轴对齐包围盒
- 以上下左右四个 float 边界定义矩形区域
- 计算中点坐标、面积
- 提供**相交检测**（`isIntersect`）和**包含检测**（`isAABBInside`）
- 四叉分割（`splitIntoQuadrants`），用于空间划分
- 支持从 `RECT` 构造

**PhysicsActorInterface** — 物理参与者接口
- 定义 `getHitBox`、`setHitBox`、`onCollision`、`initialize`、`finalize` 虚方法
- 携带 id、类型枚举（`PhysicsActorType`）

**PhysicsActorType 枚举**
- `Static` — 静态阻挡物
- `Dynamic` — 动态移动阻挡物
- `Trigger` — 非触发非阻挡（检测但不阻挡）
- `Kinematic` — 由游戏逻辑直接控制

**PhysicsActor2D** — 2D 物理参与者（实现接口）
- 持有 AABB（通过 ID 引用 `IFAABB2D`）和刚体组件
- 碰撞检测：`isCollision`、`isInside`
- 物理行为：`applyForce`、`setVielocity`、`addVielocity`
- 支持注册碰撞回调函数（`CollisionRecallFunction2D`）
- `PA2DManager` 为 `IFResourceManager<PhysicsActor2D>` 的类型别名

**RigidBody / RigidBody2D**
- `RigidBody`：质量（`_mass`）
- `RigidBody2D`：增加速度（`_vielocity`）和加速度（`_acceleration`），提供 `applyForce`（a = F / m * dT）

**Destroyable**
可销毁特性混入类：生命值管理（`getHitPoint`、`setHitPoint`、`damage`、`isDead`）。

**BroadPhaseDetectorInterface2D** — 宽相检测接口
- 纯虚类，定义 `clear`、`insert`、`remove`、`collisionDetect`、`setBounds`、`initialize`

**NarrowPhaseDetectorInterface2D** — 窄相检测接口
- 纯虚类，定义 `collisionDetect(A, vector<B>)`

**QuadTreeDetector** — 四叉树实现（实现宽相接口）
- 基于 `QuadTreeNode` 的四叉树空间划分
- 可配置节点容量（`Capacity`）和最大深度（`MaxDepth`）
- 递归子节点创建、插入、移除与碰撞检测
- 用于高效筛选潜在碰撞对，减少窄相检测的计算量

**IFPhysicWorld2D** — 2D 物理世界
- 引擎物理核心：管理所有注册的物理参与者和检测器
- 按类型（Static/Dynamic/Trigger/Kinematic）维护参与者列表
- 为每种类型分配独立的宽相检测器
- 配置重力（`setGravity`）和世界边界
- 提供 `PhysicsTick` 驱动物理步进

---

### 5. Sprite（`Isatronia::Sprite`）— 精灵渲染

**Sprite**
- 角色/物体精灵封装，关联一个动画字典（`std::unordered_map<string, size_t>` 映射动画名到 Animation ID）
- 提供动画剪辑切换（`setCurrentAnimClip`）
- 获取当前渲染目标 Image（`getRenderingTarget`）
- 设置/获取渲染模式（`setRenderingMode` / `getRenderingMode`）
- 从文件加载精灵：`loadSpriteFromFile` 按扩展名分发
- `.ifsprite` 配置支持 `sprite` 与可选 `TransparentKeyRGB=#RRGGBBAA`
- `.ase/.aseprite` 由 `AseSpriteLoader` 加载
- 生命周期状态管理：`beforeCreate` → `created` → `beforeDestroy`

**FacingDirection 枚举**
支持 2D（left/right）和 3D 四向（east/west/south/north）朝向。

---

### 6. I18n（`Isatronia::I18N`）— 国际化

**DisplayLanguage 枚举**
English、Chinese_Simplified

**LanguageConfig**
设置当前语言区域（`setLanguageLocal`）。

**CoreDict**
- 核心字典类，维护 `map<wstring, wstring>` 的键值对
- `getStringByKey` 按键获取本地化字符串
- `loadDictFromeLocal` 按当前区域加载字典文件

**CheckLocal**
全局函数，检查系统当前语言并返回对应区域标识。

---

### 7. Exceptions（`Isatronia::Exception`）— 异常体系

异常类型采用多层继承结构：

```
std::exception
  └─ Exception                    基础异常，显示错误对话框
       ├─ LogicException          逻辑错误异常
       │    └─ RuntimeException   运行时异常
       └─ FileException           文件操作异常
            └─ ImageException     图像处理异常
                 └─ BitmapFlipException  Bitmap 翻转异常
```

辅助函数 `ShowErrorDialog` 提供多种重载（`string` / `const char*` / `wstring`），用于向用户展示错误信息。

---

### 8. Common（`Isatronia::Common`）— 聚合头文件

`IsatroniaCommon.h` 集中引入核心异常和框架工具头文件，方便其他模块快速包含。另外在 `IsatroniaFramework.h` 中汇集了所有引擎模块的头文件，作为引擎的整体入口。

---

### 9. Demo（全局命名空间）— 游戏场景与示例

**GameObjectSprite**
游戏对象组合体，将一个物理参与者（`PhysicsActor2D`）和一个精灵（`Sprite`）绑定在一起。
- 构造时自动从 `PA2DManager` 分配 Actor ID
- 提供 `generateRenderingTarget` 方法，将精灵图像与物理包围盒对齐，生成渲染目标（支持摄像机偏移）

**Stage（单例）**
游戏场景/关卡管理器，是整个游戏运行时的组织核心：
- 按三种物理类型（Static/Dynamic/Kinematic）分层管理 `GameObjectSprite`
- 持有 `IFPhysicWorld2D` 实例，负责物理世界的初始化与步进
- 持有渲染目标提交函数（`RenderingTargetSubmitter`），连接引擎渲染管线
- 处理按键事件分发（`onKeyDown` / `onKeyUp`）
- 提供摄像机位置（`mCameraPosition`）支持视口滚动

`DemoGame.cpp` 提供 `DemoGameUnitTest()` 函数，在 `TestApp::GlobalInitialization` 中被调用，用于在引擎启动时加载示例游戏数据。

---

### 10. Main.cpp — 应用入口与主循环

**TestApp**（继承 `DDApp`）
- `WinMain` 入口点：创建 `TestApp` 实例，调用 `Initialize` 和 `Run`
- `GlobalInitialization`：依次初始化所有 Manager，注册 BitmapLoader 和 AnimationLoader，加载背景图，调用 `DemoGameUnitTest()` 初始化 Demo 场景，注册渲染回调
- `Update`：执行逻辑 Tick、刷新 Debug 信息（FPS、耗时）、锁定/解锁 DirectDraw 主表面、使用 `TextOut` 输出调试字符串
- `Draw`：提交背景渲染目标并触发 Stage 的场景渲染
- `MsgProc`：处理窗口消息（激活/暂停、按键、绘制、销毁），委托给 Stage 分发
- `Finalize`：依次释放 Stage、AnimationManager、ImageManager、PA2DManager、AABBManager

---

### 11. IsatroniaDemoProject — 外部演示项目

一个独立的 Visual Studio 项目，展示如何在外部项目中引用和初始化 IsatroniaFrame 引擎。其 `DemoApp` 类继承自 `DDApp`，当前为最小化实现（空壳），可作为开启新项目的模板。

---

## 文件资源目录（`rcs/`）

| 目录 | 用途 |
|---|---|
| `rcs/chara/` | 角色精灵资源 |
| `rcs/fly/` | 飞行物/子弹资源 |
| `rcs/sprites/` | 常规精灵资源 |
| `rcs/wall/` | 墙壁/场景障碍资源 |
| `rcs/bkg.bmp` | Demo 背景位图 |

---

## 模块依赖关系图（概述）

```
Main.cpp (TestApp)
  │
  ├── Demo (Stage, GameObjectSprite)
  │    └── Sprite
  │         └── Resource (Image, Animation)
  │              └── Framework (IFResourceManager, MemoryBlock, ObserverPtr)
  │
  ├── Physics (IFPhysicWorld2D, PhysicsActor2D, QuadTree, AABB)
  │    └── Framework (Timer, IFResourceManager, IFAABB2D)
  │
  └── Platform (App, DDApp)
       └── Resource (Image)
            └── Framework (Timer, Utils)

Exceptions ── 被所有模块引用
I18n ── 由 Demo/Application 按需引用
```

---

## 关键设计模式

- **单例模式**：`IFMemoryCore`、`IFResourceFactory::getInstance()`、`Stage::getInstance()`、`StaticConfig::getInstance()`
- **工厂模式**：`IFResourceFactory<T>` + `ResourceLoader<T>`，按资源类型驱动对象创建
- **外观模式**：`IFResourceManager<T>` 作为静态外观，封装对内层工厂的访问
- **策略模式**：`PixelPlotMode` 下不同坐标计算器（Fixed/Repeat/Stretch）；宽相检测器可注入不同实现
- **观察者指针（ObserverPtr）**：安全引用跟踪，避免智能指针带来的所有权耦合
- **对象池**：`MemoryBlock<T>` 实现连续内存池化，减少动态分配碎片
