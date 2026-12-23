# Code Style 修复计划

## 1. 目标

将 `IsatroniaFrame/Isatronia/**` 下的 `.cpp` 与 `.h` 文件对齐 `Document/code-style.md`，以 `Document/code analyze.md` 第 1-10 节作为修复清单。

本计划只描述修改步骤，不在此阶段修改源码。执行时按阶段提交，保证每个阶段可独立回退。

## 2. 基线保存（执行前必做）

当前工作区存在未提交的 Phase 0 改动，先保存为本地 git 基线，再开始任何代码风格修改：

1. 确认分支与工作区状态。
2. 建议新建分支：`codex/code-style-fix`。
3. 暂存并提交当前版本：
   - `git add -A`
   - `git commit -m "Save working tree before code style fixes"`
4. 记录基线 commit hash，后续阶段若出现无法修复的问题，可基于该 commit 回退。

## 3. 修复范围与不改动范围

### 修复范围

- `IsatroniaFrame/Isatronia/` 下所有 `.cpp` 与 `.h`
- 由报告列出的直接调用点，如 `Main.cpp`、`IsatroniaDemoProject/`、`IsatroniaFrame/Demo/`
- 构建工程文件中的源文件清单，如 `IsatroniaFrame.vcxproj`、`IsatroniaDemoProject.vcxproj`

### 不改动范围

- 不改变游戏逻辑、物理行为、渲染结果或公开功能
- 不处理 `.bak` 文件
- 不引入第三方库
- 不重命名命名空间本身
- 不删除已实现的功能，只做命名、布局、访问级别和清理类修改

## 4. 分阶段实施

### Phase A：机械安全修复

目标：低风险、可自动化扫描的修改。

1. 移除全部 `using namespace`。
   - 头文件中 5 处优先处理：`App.h`、`DDApp.h`、`D2DApp.h`、`I18n.h`、`PhysicsActor.h`
   - 源文件中 8 处一并处理：`App.cpp`、`DDApp.cpp`、`D2DApp.cpp`、`Sprite.cpp`、`Bitmap.cpp`、`IFPhysics.cpp`
   - 替换为 fully qualified 名称，或使用局部 `using` 类型别名。
2. 替换非豁免 `auto`。
   - 按报告第 1 节逐项替换，如 `IFPhysics.cpp:92`、`D2DApp.cpp:446`、`DDApp.cpp:414-415/534`、`IFMemory.h:594/604`、`RenderingBackend.cpp:48/52`、`Animation.cpp:156`
   - lambda、结构化绑定、范围 `for`、超长类型名保持豁免。
3. 整数显式长度。
   - `int`/`unsigned int` 改为 `__int32`/`unsigned __int32`
   - `short`/`unsigned short` 改为 `__int16`/`unsigned __int16`
   - `long long`/`unsigned long long` 改为 `__int64`/`unsigned __int64`
   - 内部代码中的 `size_t` 改为 `__int64` 或 `unsigned __int64`；STL/Windows API 边界保留 `size_t` 并显式转换
   - 字节缓冲中的 `char` 改为 `UCHAR` 或 `__int8`；字符串语义的 `char`/`wchar_t` 保留
4. 比较表达式常量左置。
   - 等式与不等式：`if (var == const)` 改为 `if (const == var)`
   - 指针空判断：`if (var != nullptr)` 改为 `if (nullptr != var)`
   - 保留语义等价；不机械反转所有 `<`/`>` 导致可读性下降，报告中明确列出的行必须处理。

每个子步骤完成后编译一次，确认无语法或链接错误。

### Phase B：方法名与函数名重命名

目标：统一方法 lowerCamelCase、自由函数 UpperCamelCase。

1. 方法名 lowerCamelCase：
   - `Timer`：`TotalTIme`、`DeltaTime`、`Reset`、`Start`、`Stop`、`Sign`、`FrameBegin`
   - `App`：`Run`、`Initialize`、`MsgProc`、`InitMainWindow`、`CreatCommandObjects`、`FlushCommandQueue`、`OnResize`、`Update`、`Draw`、`OnMouseDown/Up/Move`
   - `DDApp`：`InitDDraw`、`InitializeDrawStrategies`、`DDrawAttachClipper`、`PlotPixel`、`GetPixelRGB`、`CreatSwapChain`、`GetDDSD`、`OnResize`、`Initialize`、`InitMainWindow`、`DrawImageToDDSurface`
   - `D2DApp`：`InitD2D`、`CreateD2DResources`、`GetOrCreateBitmap`、`DrawBitmapForMode`、`OnResize`、`Initialize`、`InitMainWindow`
   - `IFMemory`：`Initialize`、`Finalize`、`load`、`get`、`release` 等
2. 自由函数 UpperCamelCase：
   - `Utils`：`getRGBAInfoInImageBuffer`、`splitKeyValue`、`splitString`、`toLower`、`strip`、`make_string`
   - `RenderingBackend`：`parseBackendType`、`parseCommandLine`、`resolveBackend`、`backendName`
3. 同步更新所有调用点：
   - `Sprite.cpp`、`Animation.cpp`、`Timer.cpp`、`App.cpp`、`DDApp.cpp`、`D2DApp.cpp`
   - `Main.cpp`、`IsatroniaDemoProject/Code/Main.cpp`、`DemoApp.cpp`
   - `DemoGame.h/cpp`、`GameObjects.cpp`
4. 方法与函数重命名必须与调用点修改放在同一提交，避免中间态无法编译。

### Phase C：变量命名与类布局

目标：满足 Hungarian Notation 与访问级别要求。

1. 临时参数和范围 `for` 临时变量：
   - 保留 `_` 前缀并统一全大写
   - 修正 `_d` -> `_D`、`_pa` -> `_PA`、`_Actor` -> `_ACTOR`、`_v` -> `_V`
   - 范围 `for` 变量补齐 `_` 前缀：`v`、`d`、`Det`、`p`、`img`、`id` 等
2. private 成员：
   - 统一使用 `_` 前缀
   - 处理 `Job.h:13`、`ResourceFactory.h:15`、`Timer.h:25-34` 及同类问题
3. public/protected 成员：
   - 保持或补齐 `m` 前缀
4. 类布局：
   - 显式声明 `public:`、`private:`、`protected:`
   - 方法区域在成员区域之前
   - 方法区域与成员区域分开
   - 无方法的纯数据类改为 `struct`
   - 含方法但成员为 public 的类，改为 private 成员并提供访问方法
5. 接口与框架类命名前缀保持现状：接口 `I` 前缀、框架类 `IF` 前缀。

### Phase D：清理

1. 删除 `Image.cpp` 与 `BitMap.h` 中被注释的旧实现，或迁移到独立文档。
2. 清理 `exceptions.h:4` 重复包含。
3. 同步更新 `Document/code analyze.md`，将已修复项标记完成，保留合理豁免说明。

### Phase E：验证与提交

1. 静态扫描：
   - `using namespace` 数量应为 0
   - 非豁免 `auto` 数量应为 0
   - `int`、`size_t`、`long long` 等非显式整数应清零或仅保留 API 边界
   - 方法名/函数名按规范重扫
2. 编译验证：
   - 构建 `IsatroniaFrame.vcxproj`，Debug x64
   - 构建 `IsatroniaDemoProject.vcxproj`，Debug x64
   - 构建命令使用当前机器 MSBuild：`F:\IDE\Visual Studio Community 2022\MSBuild\Current\Bin\amd64\MSBuild.exe`
3. 运行验证：
   - `IsatroniaDemoProject.exe --backend=ddraw --smoke-test`
   - `IsatroniaDemoProject.exe --backend=d2d --smoke-test`
   - 若 DirectDraw 在当前 Windows 环境不可用，记录为环境限制并至少验证 D2D
4. 最终提交：
   - 一个阶段一个 commit
   - 所有阶段完成后执行最终验证 commit

## 5. 提交策略

| 阶段 | 提交内容 | 建议 commit 消息 |
|---|---|---|
| 基线 | 当前工作区 | `Save working tree before code style fixes` |
| Phase A | using namespace、auto、整数、比较表达式 | `style: mechanical cleanup` |
| Phase B | 方法/函数重命名与调用点 | `style: rename methods and functions` |
| Phase C | 变量命名与类布局 | `style: align Hungarian notation and class layout` |
| Phase D | 注释清理与文档同步 | `style: cleanup and update docs` |
| Phase E | 最终验证结果 | `style: final verification` |

## 6. 验收标准

- `Document/code analyze.md` 中列出的问题全部修复，或给出明确豁免理由
- 源码中不再出现 `using namespace`
- 非豁免 `auto` 全部改为显式类型
- 整数类型全部使用显式长度
- 比较表达式常量左置
- 方法名 lowerCamelCase，自由函数 UpperCamelCase
- 类访问级别、方法/成员区域顺序符合规范
- 变量命名符合 Hungarian Notation 与临时变量规则
- Debug x64 构建通过，Demo 冒烟测试通过

## 7. 风险与决策

- 方法重命名影响面大，必须同步修改虚函数、重写、回调与外部调用点
- `size_t` 与 Windows API 交互处不可盲目替换，需保留边界转换
- private 成员 `_` 前缀改动会触及大量类，分模块提交
- 比较表达式改写必须保持语义，不做无意义反转
- 所有阶段在提交前必须通过编译，避免破坏中间状态
