# Code analyze

- 检查范围：`IsatroniaFrame/Isatronia/` 下全部 `.cpp` 与 `.h` 文件
- 规范来源：`Document/code-style.md`
- 检查方式：静态正则扫描 + 人工复核
- 检查结论：存在系统性编码规范偏差，主要集中在 `auto`、`using namespace`、显式整数长度、比较表达式、方法命名、访问级别和变量命名

## 1. `auto` 使用不符合规范

规范要求：禁止用 `auto` 声明变量，仅允许 lambda、结构化绑定、可轻易判断类型的 for-range、类型名超过 20 字母。

| 文件:行 | 问题 |
|---|---|
| `IsatroniaFrame/Isatronia/Physics/IFPhysics.cpp:92` | `auto dT = mTimer.DeltaTime();`，实际类型为 `__int64` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.cpp:446` | `const auto& imgInfo = image->getImageInfo();`，实际类型为 `ImageInfo` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.cpp:414` | `const auto& destRect = ...`，实际类型为 `RECT` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.cpp:415` | `const auto srcRect = target.image->getImageRect();`，实际类型为 `RECT` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.cpp:534` | `auto col = ubmp.getPixelRGBA(...)`，实际类型为 `RGBAInfo&` |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:594` | `auto type = std::type_index(typeid(T));`，应显式声明 |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:604` | 同上，`auto type = std::type_index(typeid(T));` |
| `IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp:48` | `const auto pos = line.find(LongPrefix);`，实际类型为 `size_t` |
| `IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp:52` | 同上，`const auto pos = ...` |
| `IsatroniaFrame/Isatronia/Resource/Animation.cpp:156` | `auto stripedval = Framework::strip(val);`，实际类型为 `std::string` |

以下 `auto` 属于规范豁免范围，未计入违规：lambda、结构化绑定、for-range、迭代器类型或类型名超过 20 字母，例如 `AABB.cpp:149`、`QuadTree.cpp:91`、`Sprite.cpp:137/169` 等。

## 2. 使用 `using namespace`

规范要求：禁止使用 `using namespace`。

| 文件:行 | 内容 |
|---|---|
| `IsatroniaFrame/Isatronia/Platform/App.h:27` | `using namespace Isatronia::Exception;` |
| `IsatroniaFrame/Isatronia/Platform/App.h:31` | `using namespace Isatronia::Framework;` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.h:27` | `using namespace Isatronia::Exception;` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.h:33` | `using namespace Isatronia::Exception;` |
| `IsatroniaFrame/Isatronia/I18n/I18n.h:15` | `using namespace std;` |
| `IsatroniaFrame/Isatronia/Physics/PhysicsActor.h:17` | `using namespace Framework;` |
| `IsatroniaFrame/Isatronia/Sprite/Sprite.cpp:12` | `using namespace Isatronia::Exception;` |
| `IsatroniaFrame/Isatronia/Sprite/Sprite.cpp:119` | `using namespace Framework;` |
| `IsatroniaFrame/Isatronia/Resource/Bitmap.cpp:12` | `using namespace Isatronia::Framework;` |
| `IsatroniaFrame/Isatronia/Physics/IFPhysics.cpp:120` | `using namespace DirectX;` |
| `IsatroniaFrame/Isatronia/Platform/App.cpp:13` | `using namespace Exception;` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.cpp:20` | `using namespace Isatronia::Exception;` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.cpp:21` | `using namespace Isatronia::Exception;` |

头文件中的 `using namespace` 会污染所有包含它的翻译单元，问题最严重。

## 3. 整数变量未使用显式长度

规范要求：整数变量必须使用显式长度类型，例如 `__int64`。

代表性违规：

| 文件:行 | 问题 |
|---|---|
| `IsatroniaFrame/Isatronia/Platform/App.h:54-58` | `int mClientWidth`、`int mClientHeight`、`int mClientBPP`、`int mFrameGap` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.h:98-99` | `int mCurBackBuffer`、`static const int SwapChainBufferCount` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.h:113` | `int mSurfaceBPP` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.cpp:116-117` | `int width`、`int height` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.cpp:436` | `size_t imageId` |
| `IsatroniaFrame/Isatronia/Resource/Bitmap.cpp:18-19` | `int fileHandle`、`int index` |
| `IsatroniaFrame/Isatronia/Resource/Bitmap.cpp:50` | `size_t imageId` |
| `IsatroniaFrame/Isatronia/Resource/Bitmap.cpp:210-215` | `const int height`、`const int width`、`register int src_y` |
| `IsatroniaFrame/Isatronia/Resource/Animation.cpp:132` | `size_t animId` |
| `IsatroniaFrame/Isatronia/Physics/AABB.cpp:150-151` | `size_t rid[4]`、`int i` |
| `IsatroniaFrame/Isatronia/Framework/Utils.h:52-53` | `int x`、`int y` |
| `IsatroniaFrame/Isatronia/Framework/Utils.cpp:120` | `const size_t pos` |
| `IsatroniaFrame/Isatronia/Framework/Utils.cpp:130-131` | `size_t start`、`size_t end` |
| `IsatroniaFrame/Isatronia/Framework/Utils.cpp:174` | `int requiredSize` |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:100-119` | 多处 `size_t` 参数和成员 |
| `IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp:47-63` | 多处 `size_t` |
| `IsatroniaFrame/Isatronia/Physics/PhysicsActor.h:101` | `size_t mAABB` |
| `IsatroniaFrame/Isatronia/Physics/RigidBody.h:18` | `long long dT`，建议使用 `__int64` |

## 4. 比较表达式未将常量放在左侧

规范要求：优先使用 `if (常量 == 变量)` 形式。

代表性违规：

| 文件:行 | 问题 |
|---|---|
| `IsatroniaFrame/Isatronia/Platform/App.cpp:202` | `if (mhMainWnd != nullptr)` |
| `IsatroniaFrame/Isatronia/Platform/App.cpp:235` | `if (mhAppInst == nullptr)` |
| `IsatroniaFrame/Isatronia/Resource/Image.cpp:129` | `if (info != nullptr)` |
| `IsatroniaFrame/Isatronia/Resource/Image.cpp:131` | `if (info != &mImageInfo)` |
| `IsatroniaFrame/Isatronia/Framework/Utils.cpp:121` | `if (pos != std::string_view::npos)` |
| `IsatroniaFrame/Isatronia/Framework/Utils.cpp:158` | `if (start == std::string_view::npos)` |
| `IsatroniaFrame/Isatronia/Framework/Utils.cpp:175` | `if (requiredSize == 0)` |
| `IsatroniaFrame/Isatronia/Resource/RGBInfo.cpp:80` | `if (r == RGBA.r && ...)` |
| `IsatroniaFrame/Isatronia/Resource/RGBInfo.cpp:87` | `if (r == RGB.r && ...)` |
| `IsatroniaFrame/Isatronia/Physics/AABB.cpp:158-170` | `if (i == 0)`、`if (i == 1)` 等 |
| `IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp:29-38` | `if (name == L"ddraw")` 等、`if (cmdLine == nullptr)` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.cpp:79` | `if (mlpDDSurefacePrimary == nullptr)` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.cpp:253` | `if (mFullScreenState == true)` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.cpp:362` | `if (r == 0 && g == 255 && b == 0)` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.cpp:517` | `if (it == m_drawStrategies.end())` |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:271-283` | `if (ptr != nullptr)` 等 |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:470` | `if (it == mIndexMapper.end())` |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:545` | `if (it == mIndexMapper.end())` |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:606` | `if (it == mFactories.end())` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.cpp:86` | `if (mhAppInst == nullptr)` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.cpp:238` | `if (mD2DFactory == nullptr || ...)` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.cpp:366` | `if (hr == D2DERR_RECREATE_TARGET)` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.cpp:450` | `if (width == 0 || height == 0)` |
| `IsatroniaFrame/Isatronia/Physics/PhysicsActor.cpp:104` | `if (mActorType != PhysicsActorType::Kinematic)` |
| `IsatroniaFrame/Isatronia/Physics/QuadTree.cpp:60` | `if (it != mRegistedActors.end())` |
| `IsatroniaFrame/Isatronia/I18n/I18n.cpp:27` | `if (LCIDToLocaleName(...) == 0)` |

## 5. 方法名不符合 lowerCamelCase

规范要求：类方法名使用 lowerCamelCase。

| 文件:行 | 问题 |
|---|---|
| `IsatroniaFrame/Isatronia/Framework/Timer.h:16-23` | `TotalTIme`、`DeltaTime`、`Reset`、`Start`、`Stop`、`Sign`、`FrameBegin` |
| `IsatroniaFrame/Isatronia/Platform/App.h:82-104` | `Run`、`Initialize`、`MsgProc`、`InitMainWindow`、`CreatCommandObjects`、`FlushCommandQueue`、`OnResize`、`Update`、`Draw`、`OnMouseDown/Up/Move` |
| `IsatroniaFrame/Isatronia/Platform/DDApp.h:63-89` | `InitDDraw`、`InitializeDrawStrategies`、`DDrawAttachClipper`、`PlotPixel`、`GetPixelRGB`、`CreatSwapChain`、`GetDDSD`、`OnResize`、`Initialize`、`InitMainWindow`、`DrawImageToDDSurface` |
| `IsatroniaFrame/Isatronia/Platform/D2DApp.h:78-108` | `InitD2D`、`CreateD2DResources`、`GetOrCreateBitmap`、`DrawBitmapForMode`、`OnResize`、`Initialize`、`InitMainWindow` |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:200-207` | `static void Initialize`、`static void Finalize` |

## 6. 自由函数名不符合 UpperCamelCase

规范要求：函数名使用 UpperCamelCase。

| 文件:行 | 问题 |
|---|---|
| `IsatroniaFrame/Isatronia/Framework/Utils.h:49` | `getRGBAInfoInImageBuffer` |
| `IsatroniaFrame/Isatronia/Framework/Utils.h:55` | `splitKeyValue` |
| `IsatroniaFrame/Isatronia/Framework/Utils.h:57` | `splitString` |
| `IsatroniaFrame/Isatronia/Framework/Utils.h:59` | `toLower` |
| `IsatroniaFrame/Isatronia/Framework/Utils.h:61` | `strip` |
| `IsatroniaFrame/Isatronia/Framework/Utils.h:63` | `make_string` |
| `IsatroniaFrame/Isatronia/Platform/RenderingBackend.h:18-27` | `parseBackendType`、`parseCommandLine`、`resolveBackend`、`backendName` |

## 7. 访问级别与类布局不符合规范

规范要求：显式声明 `public`/`private`/`protected`；方法区域与成员区域分开；先定义方法，再定义成员。

| 文件:行 | 问题 |
|---|---|
| `IsatroniaFrame/Isatronia/Exceptions/ImageException.h:16` | `ImageException` 没有 `public:`，继承构造函数默认私有 |
| `IsatroniaFrame/Isatronia/Exceptions/ImageException.h:22` | `BitmapFlipException` 同样没有显式访问级别 |
| `IsatroniaFrame/Isatronia/Physics/Detectors.h:22` | `NarrowPhaseDetectorInterface2D` 没有 `public:`，接口成员默认私有 |
| `IsatroniaFrame/Isatronia/I18n/I18n.h:24-28` | `LanguageConfig` 先写 private 成员，后写 public 方法，不符合“方法先于成员” |
| `IsatroniaFrame/Isatronia/Resource/RGBInfo.h:13-16` | 成员 `r/g/b` 在方法前声明，且重复出现多个 `public:` 区域 |
| `IsatroniaFrame/Isatronia/Resource/RGBInfo.h:32` | `RGBAInfo` 同样先声明 public 成员 `a` |
| `IsatroniaFrame/Isatronia/Resource/ResourceFactory.h:14-17` | 只有 `private:`，没有显式 `public` 区域 |
| `IsatroniaFrame/Isatronia/Physics/RigidBody.h:7-14` | 含方法的类使用 public 数据成员，建议使用 `struct` 或私有成员 |
| `IsatroniaFrame/Isatronia/Physics/AABB.h:37-41` | `IFAABB2D` 的成员全部 public，与类含方法的设计不一致 |
| `IsatroniaFrame/Isatronia/Physics/QuadTree.h:31-37` | `QuadTreeNode` 的成员全部 public |
| `IsatroniaFrame/Isatronia/Platform/IFMemory.h:179-184` | `struct FactoryBase`/`FactoryWrapper` 含方法，但按规范更应使用带显式访问级别的类 |

## 8. 变量命名不符合规范

规范要求：局部变量和参数使用 lowerCamelCase；private 成员按规范应使用 `_` 前缀。

按复核口径，函数临时参数和范围 `for` 临时变量使用 `_` 前缀时属于豁免。以下变量属于该豁免，不再计为命名违规：`_HP`、`_DMG`、`_F`、`_T`、`_PA2D`、`_M`、`_S`、`_I`、`_RT`、`_N`、`_Node`。

| 文件:行 | 问题 |
|---|---|
| `IsatroniaFrame/Isatronia/Physics/IFPhysics.cpp:23` | 范围 `for` 临时变量 `_d`，未采用全大写临时命名 |
| `IsatroniaFrame/Isatronia/Physics/IFPhysics.cpp:29` | 范围 `for` 临时变量 `_pa`，未采用全大写临时命名 |
| `IsatroniaFrame/Isatronia/Physics/IFPhysics.cpp:101,139` | lambda 参数 `_Actor`，未采用全大写临时命名 |
| `IsatroniaFrame/Isatronia/Physics/PhysicsActor.h:93-94` | 临时参数 `_v` 未采用全大写，应改为 `_V` 以与 private 成员区分 |
| `IsatroniaFrame/Isatronia/I18n/I18n.h:28` | 参数 `LanguageLocal` 首字母大写 |
| `IsatroniaFrame/Isatronia/Framework/Utils.h:49-54` | 参数 `mBuffer`、`mBitMapInfoHeader` 使用成员前缀命名局部参数 |
| `IsatroniaFrame/Isatronia/Framework/Job.h:13` | private 成员 `job` 没有 `_` 前缀 |
| `IsatroniaFrame/Isatronia/Resource/ResourceFactory.h:15` | private 成员 `mFactory` 使用 `m` 前缀而不是 `_` 前缀 |
| `IsatroniaFrame/Isatronia/Framework/Timer.h:25-34` | private 成员大量使用 `m` 前缀，按 private 成员规则应为 `_` 前缀 |

## 9. 其他值得注意的问题

- `IsatroniaFrame/Isatronia/Resource/Image.cpp` 与 `IsatroniaFrame/Isatronia/Resource/BitMap.h` 中保留了大量被注释掉的旧实现，虽然不属于编码规范条款，但会显著增加审阅成本。
- `IsatroniaFrame/Isatronia/Exceptions/exceptions.h:4` 重复包含 `Exception.h`，建议清理。

## 10. 结论

该目录整体未达到 `Document/code-style.md` 的要求。最优先需要处理的是：

1. 移除所有 `using namespace`，尤其是头文件中的 5 处。
2. 将非豁免 `auto` 改为显式类型。
3. 将 `int`、`size_t` 等整数改为显式长度类型。
4. 统一方法名 lowerCamelCase、函数名 UpperCamelCase。
5. 补齐缺失的访问级别标签，并调整方法/成员区域顺序。
6. 按规范处理 private 成员前缀和比较表达式常量左置。

本次检查仅做报告，未修改任何源码。

## 11. 本次复核

- 复核时间：2026-08-12
- 复核范围：`IsatroniaFrame/Isatronia/` 下全部 `.cpp` 与 `.h` 文件
- 复核结论：上述 1-10 节所列问题与当前代码一致；本次仍只做检查，未修改任何源码。
