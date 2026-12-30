# 框架基础设施

[English](architecture.md) | 中文

## 资源所有权

[IFMemory.h](../../../IsatroniaFrame/Isatronia/Framework/IFMemory.h) 定义旧物理资源池。图像、动画和精灵使用[受管资源](../resource/migration.zh.md)。查找工厂前先调用 `IFResourceManager<T>::initialize`。同一类型只有首次注册生效。更换加载器用 `setLoader`，从路径加载前用 `isReadyToLoad` 检查加载器是否就绪。

`MemoryBlock<T>` 在分配时初始化对象并设置 ID。释放有效 ID 时，资源池调用对象的 `finalize`，随后可以复用 ID 和存储位置。再次用该 ID 查找时可能得到另一个对象。

`ObserverPtr<T>` 保存借用的指针和本地有效标记。释放资源不会更新已有副本。资源池搬移存储后，应按 ID 重新获取仍存活的对象。释放资源时应同时丢弃 ID 和观察指针。

## 计时

[Timer.cpp](../../../IsatroniaFrame/Isatronia/Framework/Timer.cpp) 与 `Timer.h` 使用 `std::chrono::steady_clock` 度量单调流逝时间。`Isatronia::Framework` 定义命名类型别名 `Clock`、`TimePoint`、`Duration`、`Seconds`、`FloatSeconds`、`Milliseconds` 和 `Nanoseconds`。

`totalTime` 和 `deltaTime` 为 `const` 方法，返回 `Duration`，并扣除幂等的 `stop` 与 `start` 调用之间累计的暂停时间。读取 `deltaTime` 不会改变起点标记。`sign` 更新时间差起点标记；处于停止状态时，会将标记固定在停止时刻并清零自上次标记以来待扣除的暂停时长。此后若调用 `start`，从停止时刻到 `start` 之间的持续暂停时长仍会从 `deltaTime` 中扣除，因此停止期间 `deltaTime` 保持为零，恢复后仅度量 `start` 之后的活动时间。`reset` 清除暂停状态并重置所有起点。`frameBegin` 记录由 `frameBeginTime` 返回的帧开始 `TimePoint`。`pausedTime` 返回 `Duration`（在停止状态下包含正在进行的暂停时长），`isStopped` 报告暂停状态。

`totalTime`、`deltaTime`、`pausedTime`、`reset`、`start`、`stop`、`sign` 和 `frameBegin` 接受可选的可控 `TimePoint` 重载，默认值为 `Clock::now()`。`isStopped` 和 `frameBeginTime` 不接受时间点参数。

## 公共工具

[Utils.h](../../../IsatroniaFrame/Isatronia/Framework/Utils.h) 提供窗口矩形、像素访问和字符串工具。使用 `SplitKeyValue` 或 `Strip` 返回的视图期间，须保持原始文本有效。
