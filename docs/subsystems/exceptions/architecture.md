# Exceptions

English | [中文](architecture.zh.md)

## Catch boundaries

[Exception.h](../../../IsatroniaFrame/Isatronia/Exceptions/Exception.h) defines `Isatronia::Exception::Exception` as a subclass of `std::exception`. The two branches let callers choose the scope of recovery.

- [RuntimeException](../../../IsatroniaFrame/Isatronia/Exceptions/RuntimeException.h) derives from `LogicException`.
- [ImageException](../../../IsatroniaFrame/Isatronia/Exceptions/ImageException.h) derives from `FileException` and is the base of `BitmapFlipException`.

Catch a specific subtype before its base when handling it separately. [exceptions.h](../../../IsatroniaFrame/Isatronia/Exceptions/exceptions.h) includes all three headers.

## Reporting and termination

[Exception.cpp](../../../IsatroniaFrame/Isatronia/Exceptions/Exception.cpp) routes narrow strings to `MessageBoxA` and wide strings to `MessageBoxW`. The instance method `showErrorDialog()` displays `what()` and returns by default. Passing `true` calls `exit(-1)` after dismissal. Use the default when the caller needs to recover or unwind the stack.
