# 框架基础设施

[English](architecture.md) | 中文

## 资源所有权

[IFMemory.h](../../../IsatroniaFrame/Isatronia/Framework/IFMemory.h) 定义资源池。查找工厂前先调用 `IFResourceManager<T>::initialize`。同一类型只有首次注册生效。更换加载器用 `setLoader`，从路径加载前用 `isReadyToLoad` 检查加载器是否就绪。

`MemoryBlock<T>` 在分配时初始化对象并设置 ID。释放有效 ID 时，资源池调用对象的 `finalize`，随后可以复用 ID 和存储位置。再次用该 ID 查找时可能得到另一个对象。

`ObserverPtr<T>` 保存借用的指针和本地有效标记。释放资源不会更新已有副本。资源池搬移存储后，应按 ID 重新获取仍存活的对象。释放资源时应同时丢弃 ID 和观察指针。

## 计时

[Timer.cpp](../../../IsatroniaFrame/Isatronia/Framework/Timer.cpp) 用 `GetTickCount64` 计时，单位为毫秒。`reset` 设置 `totalTime` 的起点，`sign` 设置 `deltaTime` 的起点。读取时间差不会更新起点。两种读数都不会根据停止标记扣除暂停时间。

## 公共工具

[Utils.h](../../../IsatroniaFrame/Isatronia/Framework/Utils.h) 提供窗口矩形、像素访问和字符串工具。使用 `SplitKeyValue` 或 `Strip` 返回的视图期间，须保持原始文本有效。
