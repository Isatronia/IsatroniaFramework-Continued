# 演示程序

[English](architecture.md) | 中文

## 可执行应用

`IsatroniaDemoProject` 构建为链接 `IsatroniaFrame` 静态库的 `WIN32` 应用程序。它是默认的 Visual Studio 启动项目，调试器工作目录为 `IsatroniaDemoProject/`。美术资源目录（`/rcs/` 与 `/IsatroniaDemoProject/rcs/`）排除在 Git 之外。

[WinMain](../../../IsatroniaDemoProject/Code/Main.cpp) 根据[平台的后端选择](../platform/architecture.zh.md)创建 `DemoApp<D3D12App>`、`DemoApp<D2DApp>` 或 `DemoApp<DDApp>` 实例，初始化失败时不静默回退。它初始化应用并返回消息循环的结果。构造、初始化或消息循环抛出的异常若传到入口，程序会显示“Demo failed to start.”并返回 1。

[DemoApp](../../../IsatroniaDemoProject/Code/Windows/DemoApp.cpp) 在内存中生成一幅 64 × 64 的深浅蓝色棋盘图，每格为 8 × 8 像素。每次更新先开始一帧，再以重复模式提交覆盖整个客户区的图块，然后呈现并结束该帧。如果[图像](../resource/architecture.zh.md)无效或尚未加载，应用会跳过提交，继续执行该帧的其余步骤。

## 冒烟测试

传入 `--smoke-test` 可启用[平台冒烟模式](../platform/architecture.zh.md)。有关通过 `CTest` 自动执行 `--backend=d3d12`、`--backend=d2d` 和 `--backend=ddraw` 冒烟运行，以及去掉 `--smoke-test` 交互运行以观察图案和调整窗口大小后的覆盖情况，请参阅[构建验证](../../development/build.zh.md)。
