# 异常

[English](architecture.md) | 中文

## 捕获范围

[Exception.h](../../../IsatroniaFrame/Isatronia/Exceptions/Exception.h) 定义的 `Isatronia::Exception::Exception` 继承自 `std::exception`。调用方可按两个分支选择恢复范围。

- [RuntimeException](../../../IsatroniaFrame/Isatronia/Exceptions/RuntimeException.h) 继承自 `LogicException`。
- [ImageException](../../../IsatroniaFrame/Isatronia/Exceptions/ImageException.h) 继承自 `FileException`，也是 `BitmapFlipException` 的基类。

需要单独处理某个子类时，应先捕获该子类，再捕获基类。[exceptions.h](../../../IsatroniaFrame/Isatronia/Exceptions/exceptions.h) 汇总这三个头文件。

## 报错与终止

[Exception.cpp](../../../IsatroniaFrame/Isatronia/Exceptions/Exception.cpp) 用 `MessageBoxA` 显示窄字符串，用 `MessageBoxW` 显示宽字符串。实例方法 `showErrorDialog()` 默认显示 `what()` 后返回。传入 `true` 时，关闭对话框后会执行 `exit(-1)`。若调用方需要恢复或展开调用栈，应使用默认参数。
