# 构建与验证

[English](build.md) | 中文

使用配有 C++20 工具集和 Windows 10 SDK 的 Visual Studio 开发者终端，在仓库根目录执行以下命令。RTX 2070 开发机使用 x64。

## 解决方案

```powershell
msbuild IsatroniaFrame.sln /m /p:Configuration=Debug /p:Platform=x64
.\test\x64\Debug\IsatroniaFrameTests.exe
msbuild IsatroniaFrame.sln /m /p:Configuration=Release /p:Platform=x64
.\test\x64\Release\IsatroniaFrameTests.exe
```

逐条检查退出码。[控制台测试](../../test/AseLoaderTests.cpp)覆盖精灵加载。构建 Test|x64 不会执行测试。行为改变时补充针对性的回归用例。

## 人工检查

运行 `.\x64\Debug\IsatroniaDemoProject.exe`。检查绘制、输入响应、窗口激活与退出。记录实际观察结果和未测项目。构建产物不得进入 Git。
