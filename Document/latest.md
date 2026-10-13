# latest.md

## 2026-08-16 Aseprite `.ase` 加载支持

- 在 `Isatronia::Resource` 新增 `AseLoader`，解析 Aseprite v1.3 `.ase/.aseprite` 文件。
- 支持 32-bit RGBA 与 8-bit indexed 颜色深度，支持 raw、linked、compressed cel，按图层顺序执行 normal alpha 混合。
- 压缩 cel 使用自包含的 zlib/DEFLATE 解压实现，覆盖 stored、fixed、dynamic Huffman 块，不依赖 miniz/zlib。
- `RGB(0, 255, 0)` 透明色键统一转换为 `RGBAInfo(0, 0, 0, 0)`。
- `Sprite` 加载拆分为按扩展名分发：`.ase/.aseprite` 走 `loadSpriteFromAse`，其余保持 `.ifsprite` 逻辑为 `loadSpriteFromIfsprite`。
- `.ase` 的每个 tag 会生成对应 `Animation` 与独立 Image clip，无 tag 时生成默认 `animation` clip。
- 新增 `test/IsatroniaFrameTests` 控制台测试工程，验证 `rcs/chara/chara.ase` 解析、透明色键、异常输入与 Sprite 接入。
- 当前 `rcs/chara/chara.ase` 实测为 11 帧、88x110、每帧 100ms、3 个 tag；所有帧经绿色键转换后仍有可见像素。原计划中“帧 2/7/8 全透明”的假设与实际资产不一致，测试按实际资产断言。


## 2026-08-16 Sprite 加载器工厂化（已实施）

- 新增 `ISpriteLoader` 接口，统一封装精灵格式加载器的扩展名声明与 `load` 入口。
- 新增 `SpriteLoadResult`，包含动画集合、默认动画名与渲染模式，作为 loader 与 `Sprite` 之间的解耦结果。
- 新增 `SpriteLoaderFactory`，按小写扩展名注册并路由 loader；重复注册同一扩展名或未注册扩展名均抛异常。
- 新增内置 `IfspriteSpriteLoader` 与 `AseSpriteLoader`：
  - `.ifsprite` 由 `IfspriteSpriteLoader` 处理。
  - `.ase/.aseprite` 由 `AseSpriteLoader` 处理，继续依赖 `AseLoader`。
- `Sprite` 收敛为状态对象：
  - 移除 `loadSpriteFromIfsprite` / `loadSpriteFromAse`。
  - 移除 `Sprite(const std::string& path)` 构造入口。
  - 保留默认构造、移动构造、get/set、`finalize`。
  - 新增 `apply(SpriteLoadResult&&)`，支持显式编码装配。
  - `loadSpriteFromFile` 保留为外观入口，内部调用 `SpriteLoaderFactory`。
- 工厂通过 `SpriteLoaderFactory::getInstance().initializeDefault()` 注册内置 loader，引擎初始化与测试初始化均调用。
- `SpriteLoaderFactory::create(path)` 提供直接由工厂构造 `Sprite` 的入口。
- 新增文件：
  - `IsatroniaFrame/Isatronia/Sprite/SpriteLoader.h/.cpp`
  - `IsatroniaFrame/Isatronia/Sprite/IfspriteSpriteLoader.h/.cpp`
  - `IsatroniaFrame/Isatronia/Sprite/AseSpriteLoader.h/.cpp`
- 更新引擎项目、测试项目与框架聚合头文件。
- 更新测试：新增工厂初始化、扩展名路由、未知扩展名、重复注册、`create` 构造与 `loadSpriteFromFile` 外观验证。
- 验证结果：
  - Debug x64 全解决方案构建通过。
  - Debug 与 Release 测试工程构建通过。
  - Debug 与 Release 测试均输出 `All AseLoader tests passed.`
- 本轮未修改 `Document/系统模块结构与职责说明.md`。
## 2026-08-17 SpriteLoaderFactory 注册逻辑复用

- 新增私有 `registerLoaderLocked`，统一承载 loader 校验、扩展名归一化、重复注册检查、路由表写入与所有权保存。
- `SpriteLoaderFactory::registerLoader` 改为加锁后调用 `registerLoaderLocked`。
- `SpriteLoaderFactory::initializeDefault` 改为在持有同一把 `mRouteMutex` 时调用 `registerLoaderLocked` 注册内置 loader。
- 消除 `initializeDefault` 中重复的路由插入逻辑，并避免持锁状态下再次获取非递归锁。
- 测试新增连续调用 `initializeDefault()` 两次不会重复注册或抛异常的断言。
- Debug/Release 测试工程均通过，Debug x64 全解决方案构建通过。
## 2026-08-18 Demo 角色精灵切换为 .ase

- `IsatroniaFrame/Demo/GameObjects.cpp` 中角色精灵改为直接加载 `rcs/chara/chara.ase`。
- 键盘动画切换名同步为 `.ase` tag：`runR` -> `rRun`，`runL` -> `lRun`，`idle` 保持不变。
- Debug x64 全解决方案构建通过。
## 2026-08-23 TransparentKey 配置化

- 新增 `Resource::AseLoadOptions` 与 `Sprite::SpriteLoadOptions`，透明键由配置传入。
- `AseLoader::load` 支持透明键选项；未配置 `TransparentKeyRGB` 时不再执行硬编码绿色键转换。
- `.ifsprite` 配置新增 `sprite = <path>` 与可选 `TransparentKeyRGB = #RRGGBBAA`。
- `sprite` 与 `clip` 混用、非法颜色格式、`sprite` 指向非 `.ase/.aseprite` 均抛异常。
- `IfspriteSpriteLoader` 对 BMP/ifclip 动画加载后按完整 RGBA 应用透明键。
- `rcs/sprites/charaSprite.ifsprite` 改为通过 `sprite` 加载 `rcs/chara/chara.ase`，并配置 `#00FF00FF` 透明键。
- 测试覆盖带/不带透明键、非法配置、`.ase` 配置路径与 BMP/ifclip 透明键。
- Debug/Release 测试通过，Debug x64 全解决方案构建通过。