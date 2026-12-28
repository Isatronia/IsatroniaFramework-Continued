# 异常

[English](architecture.md) | 中文

## 捕获范围

[Exception.h](../../../IsatroniaFrame/Isatronia/Exceptions/Exception.h) 定义的 `Isatronia::Exception::Exception` 继承自 `std::exception`。调用方可按两个分支选择恢复范围。

- [RuntimeException](../../../IsatroniaFrame/Isatronia/Exceptions/RuntimeException.h) 继承自 `LogicException`。
- [ImageException](../../../IsatroniaFrame/Isatronia/Exceptions/ImageException.h) 继承自 `FileException`，也是 `BitmapFlipException` 的基类。

需要单独处理某个子类时，应先捕获该子类，再捕获基类。[exceptions.h](../../../IsatroniaFrame/Isatronia/Exceptions/exceptions.h) 汇总这三个头文件。

## 报错与终止

`IsatroniaFrame` 库按各操作的契约通过异常或返回结果向调用方报告错误。库内代码报错时不得弹出对话框或等待用户输入，也不得通过宏或辅助函数间接触发。由应用入口决定如何展示诊断信息。

[Exception.cpp](../../../IsatroniaFrame/Isatronia/Exceptions/Exception.cpp) 中的旧弹窗接口不符合此规则。`ShowErrorDialog` 调用 `MessageBoxA` 或 `MessageBoxW`。`showErrorDialog()` 显示 `what()`，关闭对话框后返回。传入 `true` 还会调用 `exit(-1)`。
