# 资源

[English](architecture.md) | 中文

## 图像与所有权

`Isatronia::Resource` 按资源类型使用[框架](../framework/architecture.zh.md)的资源管理器模板。`ImageManager` 和 `AnimationManager` 各自分配 ID。查询返回观察指针，调用方必须在受管对象释放前停止使用该指针。

[Image](../../../IsatroniaFrame/Isatronia/Resource/Image.cpp) 保存元数据、RGBA 像素与加载标志。生成图像时，先将元数据与像素传给 `setImage`，再调用 `setLoadState(true)` 标记图像已就绪。`unloadImage` 只清除加载标志。

`Image::getRevision() const` 返回取自进程级原子单调计数器的 `unsigned __int64` 版本号（跨越 `ImageManager::clear()` 与槽位替换持续递增），在 `initialize`、`setImage`、`setLoadState`、`unloadImage`、`setPixel` 和 `finalize` 时递增（移动构造时保留）。GPU 纹理缓存可借此版本号以 $O(1)$ 时间检测资源 ID 复用或像素替换。通过非 const 访问器（`info()`、`operator[]` 与 `getPixelRGBA()`）进行的直接修改会绕过版本号追踪，可能导致 GPU 缓存过期。

## WIC 图像解码

`WICImageLoader`（`IsatroniaFrame/Isatronia/Resource/WICImageLoader.cpp`）通过 Windows 图像处理组件（WIC）加载 `.jpg`、`.jpeg` 和 `.png` 文件，不依赖任何渲染后端。它不区分大小写检查文件扩展名，并将 WIC 容器格式校验为 `GUID_ContainerFormatJpeg` 或 `GUID_ContainerFormatPng`。

解码后的每一帧都会成为由 `ImageManager` 管理的 32 位直通 Alpha（straight-alpha）`RGBAInfo` 图像（`GUID_WICPixelFormat32bppRGBA`）：JPEG 帧为不透明（Alpha 为 `255`），PNG 帧精确保留直通 Alpha。

加载器采用先解码后分配的策略：遇到缺失、不支持、损坏或截断的输入，或尺寸/大小溢出时，会抛出异常，不分配或泄漏 `ImageManager` 槽位，也不会让 `isLoaded()` 保持为 `true`。[BitmapLoader](../../../IsatroniaFrame/Isatronia/Resource/Bitmap.cpp) 与普通 RGBA 资源保持保留且不变。

## 动画片段

[Animation](../../../IsatroniaFrame/Isatronia/Resource/Animation.cpp) 持有按顺序排列的图像 ID，并以 `Framework::Duration` 而非整数毫秒保存帧时长。替换片段、调用动画的 `finalize` 或销毁动画时，都会释放片段中的图像。播放时应使用非空片段以及正帧率或正帧时长（不设 1 毫秒下限）；向 `setFrameRate(unsigned __int32)` 传入零或向 `setFrameDuration` 传入非正时长会抛出 `std::invalid_argument`。`getFrameDuration` 和 `getFrameRate` 暴露已配置的间隔。

`getCurrentImage`（含可选的可控 `TimePoint` 重载）在取图时推进播放。它会累加经过的时间，按完整帧间隔前进，到达片段末尾后循环，并保留亚帧余量。`resetPlayback` 重置帧索引、累计余量和计时器起点。`getImageByIndex` 按片段长度对传入的索引取模，不推进播放。

在[片段文件](../../../rcs/chara/idle.ifclip)中，将 `path` 写在 `anim` 之前。相对基准路径从进程工作目录起算。`AnimationLoader::load` 读取以逗号分隔、扩展名为 `.bmp`、`.jpg`、`.jpeg` 或 `.png`（不区分大小写）的帧文件名，在不修改全局 `ImageManager` 加载器的前提下将 `.bmp` 路由到 [BitmapLoader](../../../IsatroniaFrame/Isatronia/Resource/Bitmap.cpp)，将 `.jpg`/`.jpeg`/`.png` 路由到 `WICImageLoader`。遇到缺失、不支持或损坏的帧，或空片段时，加载器抛出异常并回滚所有已加载的 `Image` ID 与当前 `Animation` ID。`framerate` 表示每秒帧数；解析失败或值为非正数时，`AnimationLoader::load` 会回退到默认 30 FPS。

## Aseprite 解码

[AseLoader](../../../IsatroniaFrame/Isatronia/Resource/AseLoader.cpp) 返回的 [AseDocument](../../../IsatroniaFrame/Isatronia/Resource/AseLoader.h) 包含画布尺寸、颜色深度、合成后的 RGBA 帧、以毫秒计的帧时长，以及带循环方向的命名标签范围。[精灵加载](../sprite/architecture.zh.md)负责将其转换为可播放的片段。

解码器接受 32 位 RGBA 图像与带调色板的 8 位索引图像，支持原始和 zlib 压缩的 cel。链接 cel 使用目标帧合成后的像素。普通 Alpha 合成会考虑图层和 cel 的不透明度。其他混合模式没有单独实现。

透明色键默认关闭。启用后，四个通道完全匹配的像素会在合成前转成透明黑色。标签范围无效、链接无法解析、索引数据缺少调色板、灰度图像及瓦片地图 cel 都会触发异常。
