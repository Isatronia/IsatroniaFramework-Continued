# 精灵

[English](architecture.md) | 中文

## 格式选择

显式选择[格式工厂](../resource/migration.zh.md)。直接加载 Aseprite 时按次提供路径和 `LoadOptions`。加载 `.ifsprite` 时只传路径，色键仅取自文件，默认关闭。

校验所选格式。未知格式或数据损坏时抛异常。嵌套片段加载失败时，两层装配均须回滚。

## Aseprite 片段

[Aseprite 适配器](../../../IsatroniaFrame/Isatronia/Sprite/AseSpriteLoader.cpp)接受 `.ase` 和 `.aseprite` 文件。它将[解码资源](../resource/architecture.zh.md)中的每个标签转换为采用固定缩放模式的动画。帧按索引升序排列，包含两个端点，忽略标签方向。范围重叠的片段各自持有独立图像。没有标签时，名为 `animation` 的单个片段覆盖全部帧。

每个片段采用统一帧时长。非正帧时长按 100 毫秒计。适配器将毫秒计的整数平均时长作为 `std::chrono::milliseconds` 直接传给 `Animation::setFrameDuration`，保留精确的毫秒间隔，包括超过 1000 毫秒的时长。

## 精灵配置

[`.ifsprite` 文件](../../../rcs/sprites/charaSprite.ifsprite)从以下两种形式中选择一种。混用或两者都缺失会触发错误。相对路径从进程工作目录起算。仓库中的角色示例使用 `sprite=rcs/chara/chara.ase`。

- `sprite` 将加载交给 Aseprite 适配器，使用适配器的缩放模式，忽略配置中的 `mode`。
- 每个 `clip <name>` 指向一个[片段文件](../resource/architecture.zh.md)，支持混合 BMP、JPEG 和 PNG 的 `.ifclip` 条目。[配置加载器](../../../IsatroniaFrame/Isatronia/Sprite/IfspriteSpriteLoader.cpp)识别 `fixed`（默认）、`repeat` 和表示拉伸的字面拼写 `strech`。片段键重复时以后者为准，其他持有者仍可保留原动画；任何加载失败都会在重新抛出前，回滚所有已加载的动画与图像。

两种形式都接受 `#RRGGBBAA` 格式的 `TransparentKeyRGB`，值无效时抛出异常。Aseprite 适配器将配置的色键传给解码器。对于命名片段，配置加载器对所有已加载帧应用相同的四通道匹配规则；若有像素发生变化，会通过 `setLoadState(true)` 刷新该 `Image` 的版本号。

## 播放与释放

`Sprite::apply` 在替换前校验整张映射。拒绝空映射、任一空动画句柄或不存在的非空默认名称。允许装配未绑定的动画，取帧时传播其异常。替换和销毁仅释放精灵自身持有的份额。

内置工厂选择无序映射的首项。用 `setCurrentAnimClip` 指定起始姿态。未知名称不改变选择，查询返回空句柄且不插入条目。`getRenderingTarget()` 返回帧的强句柄。未装配或已被移出的精灵在取帧时抛出 `std::logic_error`。
