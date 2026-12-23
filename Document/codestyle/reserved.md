# Reserved items

本次编码规范修复中，以下项目因会破坏编译、影响公共 API 或属于大范围非行为重构而被保留，未强制修改。

## 1. `size_t` 保留

`IsatroniaFrame/Isatronia/` 下仍有约 121 处 `size_t`。

原因：`size_t` 与 STL 容器、`std::string`、`std::unordered_map`、`IFResourceManager` 等标准库接口直接绑定。若全部替换为 `__int64`/`unsigned __int64`，会造成大量隐式转换、重载歧义和 API 破坏，风险高于收益。

建议：后续在资源管理器重构时，为项目内部资源 ID 引入显式长度类型，并在标准库边界统一转换。

## 2. `char`/`short` 等字节类型保留

本次只全局替换了 `int`、`unsigned int`、`long long`。`char`/`wchar_t` 等字符串相关类型以及少量 `short` 仍保留原样，避免破坏字符串、文件读写和 Windows API 语义。

## 3. 含方法类的 public 数据成员

以下类仍保留 public 数据成员：

- `IsatroniaFrame/Isatronia/Physics/RigidBody.h`
- `IsatroniaFrame/Isatronia/Physics/AABB.h`
- `IsatroniaFrame/Isatronia/Physics/QuadTree.h`

原因：这些成员被 Physics、QuadTree、碰撞检测等模块大量直接访问。改成 private 需要新增访问器并同步全部调用点，属于独立重构。

## 4. `RGBInfo` 类布局

`IsatroniaFrame/Isatronia/Resource/RGBInfo.h` 仍是“先成员、后方法”且存在多个 `public:` 区域。

原因：成员 `r/g/b/a` 被底层像素代码直接读取，重新排列类布局会影响头文件稳定性和大量源码行号，暂保留。

## 5. `IFMemory.h` 内部结构体

`FactoryBase` 与 `FactoryWrapper` 仍为含方法的 `struct`。

原因：它们是模板内部实现细节，转换为带显式访问级别的类会扩大改动面且没有功能收益。

## 6. 被注释的旧实现

`Image.cpp` 与 `BitMap.h` 中的旧 DirectDraw 注释代码未删除。

原因：内容量大且属于历史参考，删除会显著扩大本次 diff，建议单独作为清理任务处理。

## 7. DirectDraw 冒烟测试

本次只验证了 D2D 冒烟测试。DDraw 在当前 Windows 环境存在启动/窗口行为风险，未能完成自动化验证，已保留为环境限制。

## 8. 范围外文件

`Main.cpp` 与 `IsatroniaDemoProject/` 中仍有少量非 `IsatroniaFrame/Isatronia/**` 范围内的命名空间使用和整数类型，本次未强制处理。
