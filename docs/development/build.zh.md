# 构建与验证

[English](build.md) | 中文

在仓库根目录使用 CMake 4.2+（`CMakeLists.txt` 与 `CMakePresets.json`）、Visual Studio 2026 生成器（`Visual Studio 18 2026`，自 CMake 4.2 起支持）、MSVC C++20 工具集和 Windows 10 SDK。`vs2026-x64` 与 `vs2026-win32` 预设使用生成器的默认 MSVC 工具集（`v145`），不硬编码工具集版本。

## 预设与输出

构建目录为 `out/<preset>/`，包括 `lib/<Config>/IsatroniaFrame.lib` 和 `bin/<Config>/IsatroniaDemoProject.exe`。`IsatroniaFrame` 公开链接 `d3d12`、`dxgi`、`d3dcompiler`、DirectDraw（`ddraw`、`dxguid`）和 `user32`，私有链接 `gdi32`、`ole32` 和 `windowscodecs`（不再链接 `d2d1` 或 `dwrite`）。

每个架构均提供三种工作流预设：`*-debug` 构建 `Debug`，`*-release` 构建 `Release`（启用全程序优化 `/GL` 与 `/LTCG`、`/Gy`、`/Oi`、`/OPT:REF`、`/OPT:ICF`），`*-test` 复用 `Release` 并运行 `CTest`。

System 测试使用两个工作目录。在仓库根目录提供 `rcs/chara/chara.ase`，与已纳入版本控制的 `rcs/sprites/charaSprite.ifsprite` 配套使用。将两份文件按相同的相对路径复制到 `IsatroniaDemoProject/`，任一文件变更后同步更新副本。Git 忽略 ASE 和 Demo 下的副本。[精灵加载器](../subsystems/sprite/architecture.zh.md)从工作目录解析嵌套的 ASE 路径。Unit 与 Integration 测试无需外部素材。

```powershell
cmake --workflow --preset vs2026-x64-debug
ctest --preset vs2026-x64-debug
cmake --workflow --preset vs2026-x64-release
cmake --workflow --preset vs2026-x64-test
```

32 位使用 `vs2026-win32` 系列。逐条检查退出码。保留预设的空集失败策略。行为变更须补充针对性回归测试。

## 测试迁移验收

按[测试契约](testing.zh.md)核对两个架构。迁移前的四个测试程序和两次 Demo 启动共六项，尚无分层标签。保留后端套件 60 秒、其余 30 秒的超时基线，拆分时检查每项超时。

启用测试时通过 FetchContent 获取固定版本并验证哈希，仅测试目标链接 GoogleTest。首次配置允许联网，关闭 GMock。用全新构建目录验证以下禁用路径无需获取 GoogleTest 即可构建引擎和 Demo。筛选示例要求先完成迁移并构建 x64 Release 测试。

```powershell
cmake --preset vs2026-x64 -B out/no-tests -DBUILD_TESTING=OFF
cmake --build out/no-tests --config Release
ctest --preset vs2026-x64-test --show-only=json-v1
ctest --preset vs2026-x64-test -L "^Unit$" -L "^Framework$"
ctest --preset vs2026-x64-test -L "^System$"
```

## 人工检查

Visual Studio 将 `IsatroniaDemoProject` 设为默认的 `F5` 启动项目，工作目录为 `IsatroniaDemoProject/`。也可以不带 `--smoke-test` 直接运行 `.\out\vs2026-x64\bin\Debug\IsatroniaDemoProject.exe`。检查棋盘格绘制、调整窗口大小后的覆盖情况、键盘输入（`F2` 切换暂停、`Escape` 退出）、焦点激活与失活以及退出过程。记录实际观察结果和未测项目。`out/` 和 `CMakeUserPresets.json` 不得进入 Git。
