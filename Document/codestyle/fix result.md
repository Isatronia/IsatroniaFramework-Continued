# Fix result

## 检查范围

- `IsatroniaFrame/Isatronia/**` 下 `.cpp` 与 `.h`
- 依据 `Document/code-style.md`
- 执行依据 `Document/codestyle/fix plan.md`
- 未修复项目见 `Document/codestyle/reserved.md`

## 已修复内容

### Phase A：机械修复

- 移除 `IsatroniaFrame/Isatronia/` 下全部 `using namespace`。
- 将非豁免 `auto` 改为显式类型，如 `__int64`、`RECT`、`RGBAInfo`、`std::type_index`、`std::string` 等。
- 将 `int` 改为 `__int32`，`long long` 改为 `__int64`，`unsigned int` 改为 `unsigned __int32`。
- 修正报告列出的比较表达式，统一为常量左置。

### Phase B：方法与函数命名

- `Timer` 方法改为 lowerCamelCase：`totalTime`、`deltaTime`、`reset`、`start`、`stop`、`sign`、`frameBegin`。
- `App`、`DDApp`、`D2DApp` 方法改为 lowerCamelCase，并同步更新 `Main.cpp`、Demo 工程中的虚函数覆盖与调用点。
- `Utils` 自由函数改为 UpperCamelCase：`GetRGBAInfoInImageBuffer`、`SplitKeyValue`、`SplitString`、`ToLower`、`Strip`、`MakeString`。
- `RenderingBackend` 自由函数改为 UpperCamelCase：`ParseBackendType`、`ParseCommandLine`、`ResolveBackend`、`BackendName`。
- `IFMemory`、`ImageManager`、`AnimationManager`、`AABBManager` 等静态方法统一为 lowerCamelCase。

### Phase C：变量与类布局

- `PhysicsActor.h` 临时参数 `_v` 修正为 `_V`。
- `IFPhysics.cpp` 临时参数/范围 for 变量修正为 `_D`、`_PA`、`_ACTOR`、`_V`、`_DET` 等。
- `Animation.cpp`、`RenderingBackend.cpp`、`D2DApp.cpp` 等范围 for 临时变量补齐 `_` 前缀。
- `Timer`、`Job` 的 private 成员改为 `_` 前缀。
- `ImageException`、`NarrowPhaseDetectorInterface2D` 补齐 `public:`。
- `LanguageConfig` 调整为方法在前、成员在后。
- `ResourceFactory` 改为无方法的 `struct`。

### Phase D：验证

- `IsatroniaDemoProject.vcxproj` Debug x64 构建通过。
- D2D 冒烟测试通过：`--backend=d2d --smoke-test`。
- 静态扫描确认 `IsatroniaFrame/Isatronia/` 下：
  - `using namespace` 数量为 0
  - 非豁免 `auto` 数量为 0
  - `int`、`long long`、`unsigned int` 数量为 0

## Git 提交

- 基线提交：`b2b5048 Save working tree before code style fixes`
- 风格修复提交：`6d0c322 style: apply code style fixes to Isatronia`
- 当前分支：`codex/code-style-fix`

## 遗留项

详见 `Document/codestyle/reserved.md`，主要包括 `size_t`、`char`/`short`、public 数据成员类、`RGBInfo` 布局、`IFMemory` 内部结构体、注释旧代码以及 DDraw 冒烟验证。
