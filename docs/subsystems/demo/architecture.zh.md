# 演示程序

[English](architecture.md) | 中文

## 可执行应用

[WinMain](../../../IsatroniaDemoProject/Code/Main.cpp) 根据[平台的后端选择](../platform/architecture.zh.md)创建 `DemoApp<D2DApp>` 或 `DemoApp<DDApp>` 实例。它初始化应用并返回消息循环的结果。构造、初始化或消息循环抛出的异常若传到入口，程序会显示“Demo failed to start.”并返回 1。

[DemoApp](../../../IsatroniaDemoProject/Code/Windows/DemoApp.cpp) 在内存中生成一幅 64 × 64 的深浅蓝色棋盘图，每格为 8 × 8 像素。每次更新先开始一帧，再以重复模式提交覆盖整个客户区的图块，然后呈现并结束该帧。如果[图像](../resource/architecture.zh.md)无效或尚未加载，应用会跳过提交，继续执行该帧的其余步骤。

## 冒烟测试

传入 `--smoke-test` 可启用[平台冒烟模式](../platform/architecture.zh.md)。去掉该参数运行，即可观察图案并检查调整窗口大小后是否仍覆盖客户区。

## 引擎示例

独立的 [DemoGame 示例](../../../IsatroniaFrame/Demo/DemoGame.cpp)演示如何在场景中结合[精灵](../sprite/architecture.zh.md)和[物理系统](../physics/architecture.zh.md)。棋盘应用不会创建这个场景。

`GameObjectSprite` 持有一个物理实体 ID。向 `Stage` 注册对象时，场景将实体注册到物理世界，并把对象移入对应的实体分组。查询时需指定分组及从 1 开始的索引，索引无效时返回空观察指针。

`Stage::onPhysics` 推进物理世界。绑定渲染上下文后，`onRendering` 依次提交静态、动态和运动学分组。每条命令将实体碰撞框减去相机位置，作为精灵图像的目标矩形。
