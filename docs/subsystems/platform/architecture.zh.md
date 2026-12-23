# Windows 平台

[English](architecture.md) | 中文

## 窗口与消息循环

[App.cpp](../../../IsatroniaFrame/Isatronia/Platform/App.cpp) 注册窗口类，通过 `AppMainWndProc` 将 Win32 消息转交当前 `App`。窗口初始化失败会抛出 `std::runtime_error`。

`run` 优先分派待处理消息。消息队列为空、帧间隔已过且应用未暂停时，循环调用 `update`。窗口失去激活状态时暂停更新，重新激活时恢复。F2 切换暂停状态。按下 Escape 或销毁窗口会投递退出消息。

冒烟模式在首次更新完成后投递退出消息，不检查实际显示的像素。

## 后端选择

[RenderingBackend.cpp](../../../IsatroniaFrame/Isatronia/Platform/RenderingBackend.cpp) 接受 `--backend=` 和 `/backend=`，参数值不区分大小写。只有 `d2d` 会选中 Direct2D。其余请求均解析为 DirectDraw，包括缺省值、未知名称、Direct3D 12 和 OpenGL。

调用方可用的操作和能力见[渲染接口](../rendering/architecture.zh.md)。
