# 精灵

[English](architecture.md) | 中文

## 注册加载器

加载内置格式前，调用 `SpriteLoaderFactory::getInstance().initializeDefault()`。初始化成功后重复调用没有效果。[工厂](../../../IsatroniaFrame/Isatronia/Sprite/SpriteLoader.cpp)接管每个 [ISpriteLoader](../../../IsatroniaFrame/Isatronia/Sprite/SpriteLoader.h)，将带前导点的扩展名转换为小写后比较。加载器为空、扩展名为空或其他加载器已注册该扩展名时，注册失败。加载未注册的扩展名会抛出异常。

注册时使用独占锁，加载时持有共享锁直到加载器调用结束。自定义加载器必须允许并发调用，并避免在加载期间注册扩展名。

## Aseprite 片段

[Aseprite 适配器](../../../IsatroniaFrame/Isatronia/Sprite/AseSpriteLoader.cpp)接受 `.ase` 和 `.aseprite` 文件。它将[解码资源](../resource/architecture.zh.md)中的每个标签转换为采用固定缩放模式的动画。帧按索引升序排列，包含两个端点，忽略标签方向。范围重叠的片段各自持有独立图像。没有标签时，名为 `animation` 的单个片段覆盖全部帧。

每个片段采用统一帧时长。非正帧时长按 100 毫秒计。适配器将毫秒计的整数平均时长作为 `std::chrono::milliseconds` 直接传给 `Animation::setFrameDuration`，保留精确的毫秒间隔，包括超过 1000 毫秒的时长。

## 精灵配置

[`.ifsprite` 文件](../../../rcs/sprites/charaSprite.ifsprite)从以下两种形式中选择一种。混用或两者都缺失会触发错误。相对路径从进程工作目录起算。仓库中的角色示例使用 `sprite=rcs/chara/chara.ase`。

- `sprite` 将加载交给 Aseprite 适配器，使用适配器的缩放模式，忽略配置中的 `mode`。
- 每个 `clip <name>` 指向一个[片段文件](../resource/architecture.zh.md)，支持混合 BMP、JPEG 和 PNG 的 `.ifclip` 条目。[配置加载器](../../../IsatroniaFrame/Isatronia/Sprite/IfspriteSpriteLoader.cpp)识别 `fixed`（默认）、`repeat` 和表示拉伸的字面拼写 `strech`。重复的片段键会释放先前的动画 ID；任何加载失败都会在重新抛出前，回滚所有已加载的动画与图像。

两种形式都接受 `#RRGGBBAA` 格式的 `TransparentKeyRGB`，值无效时抛出异常。Aseprite 适配器将配置的色键传给解码器。对于命名片段，配置加载器对所有已加载帧应用相同的四通道匹配规则；若有像素发生变化，会通过 `setLoadState(true)` 刷新该 `Image` 的版本号。

## 播放与释放

[Sprite::apply](../../../IsatroniaFrame/Isatronia/Sprite/Sprite.cpp) 在释放原有动画前检查输入，拒绝空动画映射以及非空但不存在的默认名称。成功后，精灵接管动画 ID。替换内容、调用精灵的 `finalize` 或销毁精灵时，都会释放这些动画。

内置加载器选择无序映射的首项。需要指定起始姿态时，使用 `setCurrentAnimClip` 选择已知片段。名称不存在时，当前选择保持不变。`getRenderingTarget` 返回当前帧的观察指针。
