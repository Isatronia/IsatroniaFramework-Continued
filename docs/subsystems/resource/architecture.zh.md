# 资源

[English](architecture.md) | 中文

## 图像与所有权

通过[格式工厂](migration.zh.md)创建受管图像。有效句柄确定管理器内的身份。就绪状态、尺寸和像素数量须分别检查。外部图像无论带什么数字标记都属于非受管图像。

[Image](../../../IsatroniaFrame/Isatronia/Resource/Image.cpp) 保存元数据、RGBA 像素与加载标志。生成图像时，先将元数据与像素传给 `setImage`，再调用 `setLoadState(true)` 标记图像已就绪。`unloadImage` 只清除加载标志。

`Image::getRevision() const` 返回进程级单调原子计数器生成的 `unsigned __int64` 内容版本。槽位复用不会重置计数器。移动构造保留版本。成功调用 `setImage`、`setLoadState`、`unloadImage` 和 `setPixel` 会推进版本。通过 `info()`、`operator[]` 或 `getPixelRGBA()` 直接修改会绕过追踪。最后一次修改完成且数据有效后，须在消费前刷新版本，例如对已就绪图像调用 `setLoadState(true)`，否则 GPU 缓存可能过期。

## WIC 图像解码

`WICImageLoader`（`IsatroniaFrame/Isatronia/Resource/WICImageLoader.cpp`）通过 Windows 图像处理组件（WIC）加载 `.jpg`、`.jpeg` 和 `.png` 文件，不依赖任何渲染后端。它不区分大小写检查文件扩展名，并将 WIC 容器格式校验为 `GUID_ContainerFormatJpeg` 或 `GUID_ContainerFormatPng`。

解码后的每一帧都会成为受管的 32 位直通 Alpha（straight-alpha）`RGBAInfo` 图像（`GUID_WICPixelFormat32bppRGBA`）：JPEG 帧为不透明（Alpha 为 `255`），PNG 帧精确保留直通 Alpha。

WIC 完整解码后才可预留 Image 槽位。输入缺失、不支持、损坏、截断以及大小或尺寸溢出时抛异常，既不预留也不发布。随后构造失败时撤销预留，不推进代数。

## BMP 布局

接受既有 RGB565、24 位 BGR 和 32 位 BGRA 布局，包括 24、32 位 `BI_RGB` 和 `tile.bmp` 的 32 位 `BI_BITFIELDS` 布局（56 字节信息头，像素偏移 70）。完整读取并校验两个头部。8 位索引 BMP 即使调色板完整也须在读取调色板前拒绝。此限制不适用于索引色 Aseprite 文件。

按实际文件范围检查声明的像素偏移和四字节对齐后的完整行数据范围。保留行序和通道。定位失败或短读时，即使只缺最后一个填充字节，也须抛异常、关闭文件且不交付图像。

## 动画片段

[Animation](../../../IsatroniaFrame/Isatronia/Resource/Animation.cpp) 按序保存图像句柄。未绑定时也可设置正帧率或正的 `Framework::Duration` 帧时长，不设 1 毫秒下限。`setFrameRate` 传零或 `setFrameDuration` 传非正时长抛出 `std::invalid_argument`。用 `getFrameDuration` 或 `getFrameRate` 查询间隔。

`setClip` 遇到空序列或任一空句柄时抛出 `std::invalid_argument`，保留旧片段和计时。成功绑定从首帧开始。可重复调用 `clearClip()` 解除绑定，仅释放本动画持有的份额。两种操作均以成功时刻重置播放状态。未绑定时，两个当前帧重载和按索引取帧均在推进或索引前抛出 `std::logic_error`。

`getCurrentImage`（含可选的可控 `TimePoint` 重载）在取图时推进播放。它会累加经过的时间，按完整帧间隔前进，到达片段末尾后循环，并保留亚帧余量。`resetPlayback` 重置帧索引、累计余量和计时器起点。`getImageByIndex` 按片段长度对传入的索引取模，不推进播放。

在[片段文件](../../../rcs/chara/idle.ifclip)中将 `path` 写在 `anim` 之前。相对路径从工作目录起算。按逗号分隔帧名，扩展名不区分大小写。`.bmp` 委托 BMP 解码器，`.jpg`、`.jpeg` 和 `.png` 委托 WIC。空片段、帧缺失、格式不支持或损坏时抛异常并释放全部中间句柄。`framerate` 无效或非正时回退到 30 FPS。

## Aseprite 解码

[AseLoader](../../../IsatroniaFrame/Isatronia/Resource/AseLoader.cpp) 返回的 [AseDocument](../../../IsatroniaFrame/Isatronia/Resource/AseLoader.h) 包含画布尺寸、颜色深度、合成后的 RGBA 帧、以毫秒计的帧时长，以及带循环方向的命名标签范围。[精灵加载](../sprite/architecture.zh.md)负责将其转换为可播放的片段。

解码器接受 32 位 RGBA 图像与带调色板的 8 位索引图像，支持原始和 zlib 压缩的 cel。链接 cel 使用目标帧合成后的像素。普通 Alpha 合成会考虑图层和 cel 的不透明度。其他混合模式没有单独实现。

透明色键默认关闭。启用后，四个通道完全匹配的像素会在合成前转成透明黑色。标签范围无效、链接无法解析、索引数据缺少调色板、灰度图像及瓦片地图 cel 都会触发异常。
