# 构建与验证

[English](build.md) | 中文

在仓库根目录使用 CMake 4.2+（`CMakeLists.txt` 与 `CMakePresets.json`）、Visual Studio 2026 生成器（`Visual Studio 18 2026`，自 CMake 4.2 起支持）、MSVC C++20 工具集和 Windows 10 SDK。`vs2026-x64` 与 `vs2026-win32` 预设使用生成器的默认 MSVC 工具集（`v145`），不硬编码工具集版本。

## 预设与输出

每个配置预设在 `out/<preset>/` 下生成构建目录，产物包括 `lib/<Config>/IsatroniaFrame.lib`、`bin/<Config>/IsatroniaDemoProject.exe`、`bin/<Config>/IsatroniaFrameTests.exe`、`bin/<Config>/IsatroniaTimingTests.exe`、`bin/<Config>/IsatroniaBackendTests.exe` 和 `bin/<Config>/IsatroniaWicTests.exe`。`IsatroniaFrame` 公开链接 `d3d12`、`dxgi`、`d3dcompiler`、DirectDraw（`ddraw`、`dxguid`）和 `user32`，私有链接 `gdi32`、`ole32` 和 `windowscodecs`（不再链接 `d2d1` 或 `dwrite`）。

每个架构均提供三种工作流预设：`*-debug` 构建 `Debug`，`*-release` 构建 `Release`（启用全程序优化 `/GL` 与 `/LTCG`、`/Gy`、`/Oi`、`/OPT:REF`、`/OPT:ICF`），`*-test` 复用 `Release` 并运行 `CTest`。

美术资源目录（`/rcs/` 与 `/IsatroniaDemoProject/rcs/`）被 Git 忽略，因此在运行测试前必须在仓库根目录本地放置 `rcs/chara/chara.ase` 与 `rcs/sprites/charaSprite.ifsprite`，否则测试运行会失败并阻塞验证。

```powershell
cmake --workflow --preset vs2026-x64-debug
ctest --preset vs2026-x64-debug
cmake --workflow --preset vs2026-x64-release
cmake --workflow --preset vs2026-x64-test
```

如需 32 位构建，请替换为 `vs2026-win32` 系列预设。逐条检查命令退出码。`CTest` 共注册 6 项测试：[控制台测试](../../test/AseLoaderTests.cpp)（`IsatroniaFrameTests`）、`IsatroniaTimingTests`、`IsatroniaBackendTests`、`IsatroniaWicTests`（使用自包含临时测试文件，不依赖 `/rcs/`），以及两次[演示程序](../subsystems/demo/architecture.zh.md) `--smoke-test` 运行（使用 `--backend=d3d12` 的 `IsatroniaDemoSmokeD3D12` 与使用 `--backend=ddraw` 的 `IsatroniaDemoSmokeDDraw`）。`IsatroniaBackendTests` 强制设置 `TIMEOUT 60`，其余 5 项测试（`IsatroniaFrameTests`、`IsatroniaTimingTests`、`IsatroniaWicTests`、`IsatroniaDemoSmokeD3D12`、`IsatroniaDemoSmokeDDraw`）强制设置 `TIMEOUT 30`。预设通过 `--no-tests=error`（`noTestsAction: "error"`）要求必须发现测试。行为改变时补充针对性的回归用例。

## 人工检查

Visual Studio 将 `IsatroniaDemoProject` 设为默认的 `F5` 启动项目，工作目录为 `IsatroniaDemoProject/`。也可以不带 `--smoke-test` 直接运行 `.\out\vs2026-x64\bin\Debug\IsatroniaDemoProject.exe`。检查棋盘格绘制、调整窗口大小后的覆盖情况、键盘输入（`F2` 切换暂停、`Escape` 退出）、焦点激活与失活以及退出过程。记录实际观察结果和未测项目。`out/` 和 `CMakeUserPresets.json` 不得进入 Git。
