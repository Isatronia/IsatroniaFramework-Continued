# Exceptions

English | [中文](architecture.zh.md)

## Catch boundaries

[Exception.h](../../../IsatroniaFrame/Isatronia/Exceptions/Exception.h) defines `Isatronia::Exception::Exception` as a subclass of `std::exception`. The two branches let callers choose the scope of recovery.

- [RuntimeException](../../../IsatroniaFrame/Isatronia/Exceptions/RuntimeException.h) derives from `LogicException`.
- [ImageException](../../../IsatroniaFrame/Isatronia/Exceptions/ImageException.h) derives from `FileException` and is the base of `BitmapFlipException`.

Catch a specific subtype before its base when handling it separately. [exceptions.h](../../../IsatroniaFrame/Isatronia/Exceptions/exceptions.h) includes all three headers.

## Reporting and termination

The `IsatroniaFrame` library reports errors to its caller through the operation’s documented exception or result. When reporting errors, library code MUST NOT open dialogs or wait for user input, even through macros or helper functions. The application entry point decides how to present diagnostics.

The legacy helpers in [Exception.cpp](../../../IsatroniaFrame/Isatronia/Exceptions/Exception.cpp) violate this rule. `ShowErrorDialog` calls `MessageBoxA` or `MessageBoxW`. `showErrorDialog()` displays `what()` and returns after dismissal. Passing `true` also calls `exit(-1)`.
