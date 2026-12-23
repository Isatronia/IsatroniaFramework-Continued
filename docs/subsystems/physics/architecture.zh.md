# 二维物理

[English](architecture.md) | 中文

## 世界初始化

[IFPhysicWorld2D](../../../IsatroniaFrame/Isatronia/Physics/IFPhysics.h) 按对象类型保存对象 ID 和粗检测器。调用 `initialize` 注册包围盒和物理对象管理器。设置世界边界，用 `registActor` 注册对象，再调用 `initializeDetectors` 建立静态索引。默认检测器采用[四叉树](../../../IsatroniaFrame/Isatronia/Physics/QuadTree.h)。

在第一次更新前调用 `signTimer`，为首次[计时](../framework/architecture.zh.md)设置起点。

## 碰撞处理

[PhysicsTick](../../../IsatroniaFrame/Isatronia/Physics/IFPhysics.cpp) 先处理运动学对象，再处理动态对象。对每个对象施加重力并更新后，按运动学、触发器、静态、动态的顺序查询检测器。

物理世界直接比较候选碰撞盒。重叠或包含检测通过时，调用当前对象的 `onCollision`。该循环尚未使用独立的[精检测接口](../../../IsatroniaFrame/Isatronia/Physics/Detectors.h)。

每个运动对象经过世界边界检查后才加入索引。更新结束时清空运动学和动态索引。循环会查询触发器索引，但未向其中插入触发器对象。

## 清理

`clear` 释放已注册的对象并重置检测器，仍保留原来的 ID 列表。再次更新同一个物理世界时，不能假定注册列表为空。
