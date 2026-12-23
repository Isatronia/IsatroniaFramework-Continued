# Build and verify

English | [中文](build.zh.md)

Use a Visual Studio developer shell with the C++20 toolset and Windows 10 SDK. Run these commands at the repository root. Use x64 on the RTX 2070 development machine.

## Solution

```powershell
msbuild IsatroniaFrame.sln /m /p:Configuration=Debug /p:Platform=x64
.\test\x64\Debug\IsatroniaFrameTests.exe
msbuild IsatroniaFrame.sln /m /p:Configuration=Release /p:Platform=x64
.\test\x64\Release\IsatroniaFrameTests.exe
```

Check exit codes after each command. The [console tests](../../test/AseLoaderTests.cpp) cover sprite loading. Building Test|x64 does not run them. Add focused regression cases for changed behavior.

## Manual check

Run `.\x64\Debug\IsatroniaDemoProject.exe`. Inspect drawing, input response, window activation and shutdown. Record what you observed, including untested items. Keep build products out of Git.
