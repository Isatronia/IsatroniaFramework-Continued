# 测试迁移对照表

[English](test-migration.md) | 中文

以 `38382aa` 的 `test/<来源>Tests.cpp` 与两个 Demo 入口为基线。按[测试契约](testing.zh.md)核对每个分支的输入、断言、失败路径和清理。下表为建议归属，破折号表示尚未验证。基线与迁移后均按配置记录资源、命令、结果、限制和日志位置。填入实际 ID，可一对多。用例数量相同不能证明覆盖等价。验收时冻结，在下次发布周期结束时移除此表、对应译文、摘要及入口链接。

| 来源 | 旧函数或参数 | 建议归属 | 实际 ID |
|---|---|---|---|
| AseLoader | `testAseLoader` | Resource / Integration + Demo / System | — |
| AseLoader | `testSpriteLoaderFactory` | Resource / Integration | — |
| AseLoader | `testSpriteConfigValidation` | Sprite / Integration | — |
| AseLoader | `testMalformedFiles` | Sprite / Integration | — |
| AseLoader | `testSpriteIntegration` | Sprite / Integration + Demo / System | — |
| Backend | `TestBackendSelectionAndFallbackChain` | Platform / Integration | — |
| Backend | `TestInitFailureCleanupAndPreInitPresent` | Platform / Integration | — |
| Backend | `TestClearVSyncResizeAndExit` | Platform / Integration | — |
| Backend | `TestFenceStressAndDebugLayer` | Platform / Integration | — |
| Backend | `TestAsymmetricRgbaFixedRepeatStretch` | Rendering / Integration | — |
| Backend | `TestStraightAlphaBlending` | Rendering / Integration | — |
| Backend | `TestResourceIdReuseAndRevisionInvalidation` | Rendering / Integration | — |
| Backend | `TestFailedPresentDiscardAndLifetime` | Rendering / Integration | — |
| Backend | `TestBuiltInAsciiDebugText` | Rendering / Integration | — |
| Backend | `TestConcurrentTakeLastReadback` | Rendering / Integration | — |
| Timing | `TestTimer` | Framework / Unit | — |
| Timing | `TestAnimation` | Resource / Unit | — |
| Timing | `TestPhysics` | Physics / Unit | — |
| Timing | `TestFramePacer` | Platform / Unit | — |
| Timing | `TestAseSpriteLoaderDurations` | Resource / Integration | — |
| Timing | `TestBackendFrameTiming` | Platform / Integration | — |
| WicLoader | `TestWicLoadPngExact` | Resource / Integration | — |
| WicLoader | `TestWicLoadJpegOpaqueAndTolerance` | Resource / Integration | — |
| WicLoader | `TestWicFailureNoLeak` | Resource / Integration | — |
| WicLoader | `TestWicUnicodePath` | Resource / Integration | — |
| WicLoader | `TestMixedIfclipAndIfsprite` | Sprite / Integration | — |
| WicLoader | `TestMixedClipAndSpriteRollback` | Sprite / Integration | — |
| WicLoader | `TestRepeatedLoadReleaseLifecycle` | Resource / Integration | — |
| Demo | `--smoke-test --backend=d3d12` | Demo / System | — |
| Demo | `--smoke-test --backend=ddraw` | Demo / System | — |

## 拆分时核对

- ASE 保留 88 × 110、32 位、11 帧、每帧 100 ms、三个标签范围及绿色键启用和禁用时的像素断言。集成层生成数据，真实文件与精灵行为在系统层复验。
- Timing 分开验证 FramePacer 边界与 App 包装接口。后者归 Platform Integration。保留双后端帧记录及 ASE 时长验证。
- Backend 保留回退、初始化清理、同步与调试层、像素回读、缓存失效、失败后丢弃及并发场景。
- WIC 保留 PNG 精确值、JPEG 容差、Unicode 路径、混合资源回滚及重复释放。两次 Demo 启动均须区分棋盘格与真实资源绘制。
