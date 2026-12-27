# 测试迁移对照表

[English](test-migration.md) | 中文

以 `38382aa` 的 `test/<来源>Tests.cpp` 与两个 Demo 入口为基线。按[测试契约](testing.zh.md)核对每个分支的输入、断言、失败路径和清理。下表为建议归属，破折号表示尚未验证。基线与迁移后均按配置记录资源、命令、结果、限制和日志位置。填入实际 ID，可一对多。用例数量相同不能证明覆盖等价。验收时冻结，在下次发布周期结束时移除此表、对应译文、摘要及入口链接。

| 来源 | 旧函数或参数 | 建议归属 | 实际 ID |
|---|---|---|---|
| AseLoader | `testAseLoader` | Resource / Integration + Demo / System | `Resource.AseLoader.SyntheticCharacterDimensionsTagsAndGreenKey`, `Demo.RealAssets.CharaAseContract` |
| AseLoader | `testSpriteLoaderFactory` | Resource / Integration | `Resource.SpriteLoaderFactory.DefaultRegistrationAndDuplicateRejection` |
| AseLoader | `testSpriteConfigValidation` | Sprite / Integration | `Sprite.SpriteConfig.RejectsInvalidTransparentKeyMixedKeysAndNonAseSprite` |
| AseLoader | `testMalformedFiles` | Sprite / Integration | `Resource.AseLoader.RejectsMalformedMagicAndTruncatedFile` |
| AseLoader | `testSpriteIntegration` | Sprite / Integration + Demo / System | `Sprite.SpriteIntegration.SyntheticAseAndBmpClipSprites`, `Demo.RealAssets.CharaSpriteIntegration` |
| Backend | `TestBackendSelectionAndFallbackChain` | Platform / Integration | `Platform.BackendSelection.ParseBackendType`, `Platform.BackendSelection.ParseCommandLine`, `Platform.BackendSelection.SupportedAndFallbackChain`, `Platform.BackendCapabilities.D3D12CapabilitiesAndAdapterInfo`, `Platform.BackendCapabilities.DDrawCapabilities` |
| Backend | `TestInitFailureCleanupAndPreInitPresent` | Platform / Integration | `Platform.D3D12Lifecycle.InitFailureCleanupAndPreInitPresent` |
| Backend | `TestClearVSyncResizeAndExit` | Platform / Integration | `Platform.D3D12Lifecycle.ClearVSyncResizeAndExit` |
| Backend | `TestFenceStressAndDebugLayer` | Platform / Integration | `Platform.D3D12Lifecycle.FenceStressAndDebugLayer` |
| Backend | `TestAsymmetricRgbaFixedRepeatStretch` | Rendering / Integration | `Rendering.D3D12Rendering.AsymmetricRgbaFixedRepeatStretch` |
| Backend | `TestStraightAlphaBlending` | Rendering / Integration | `Rendering.D3D12Rendering.StraightAlphaBlending` |
| Backend | `TestResourceIdReuseAndRevisionInvalidation` | Rendering / Integration | `Resource.ImageRevision.MonotonicAcrossMutationsAndPreservedOnMove`, `Rendering.D3D12Rendering.ResourceIdReuseAndRevisionInvalidation` |
| Backend | `TestFailedPresentDiscardAndLifetime` | Rendering / Integration | `Rendering.D3D12Rendering.FailedPresentDiscardAndLifetime` |
| Backend | `TestBuiltInAsciiDebugText` | Rendering / Integration | `Rendering.D3D12Rendering.BuiltInAsciiDebugText` |
| Backend | `TestConcurrentTakeLastReadback` | Rendering / Integration | `Rendering.D3D12Rendering.ConcurrentTakeLastReadback` |
| Timing | `TestTimer` | Framework / Unit | `Framework.Timer.InitialState`, `Framework.Timer.ClampsBeforeBase`, `Framework.Timer.NonMutatingReadsAndSign`, `Framework.Timer.StopStartPauseAccumulation`, `Framework.Timer.StopSignStartBoundary`, `Framework.Timer.FrameBeginAndReset` |
| Timing | `TestAnimation` | Resource / Unit | `Resource.Animation.PlaybackAdvanceAndWrap`, `Resource.Animation.SubMillisecondFrameRate`, `Resource.Animation.RejectsNonPositiveRateAndDuration` |
| Timing | `TestPhysics` | Physics / Unit | `Physics.World2D.GravityIntegrationAndSubMillisecondPrecision` |
| Timing | `TestFramePacer` | Platform / Unit | `Platform.FramePacer.OnGridAndNearDeadlineOverrunAt60Fps`, `Platform.FramePacer.ResetAndSetTargetFrameRateReanchor`, `Platform.FramePacer.PauseResumeIdempotentNoReplay`, `Platform.FramePacer.RejectsZeroFrameRate`, `Platform.FramePacer.MaxTargetFrameRateBoundary`, `Platform.FramePacerRates.ExactOneSecondGrid/{Fps60,Fps144,Fps240}`, `Platform.FramePacerRates.OffGridOverrunStaysOnGrid/{Fps60,Fps144,Fps240}`, `Platform.FramePacerRates.LongStallStaysOnGrid/{Fps60,Fps144,Fps240}`, `Platform.FramePacerRates.ConsecutiveOverrunsRecoverToOneSecondGrid/{Fps60,Fps144,Fps240}`, `Platform.AppFrameRate.WrapperUpdatesAndRejectsInvalidRates` |
| Timing | `TestAseSpriteLoaderDurations` | Resource / Integration | `Resource.AseSpriteDurations.PreservesOrDefaultsDuration/{Duration150ms,Duration300ms,Duration1500ms,DurationZeroDefaults100ms}` |
| Timing | `TestBackendFrameTiming` | Platform / Integration | `Platform.BackendFrameTiming.D3D12PhasesAndReadback`, `Platform.BackendFrameTiming.DDrawPhasesAndDiscard` |
| WicLoader | `TestWicLoadPngExact` | Resource / Integration | `Resource.WicLoaderTest.LoadPngExact` |
| WicLoader | `TestWicLoadJpegOpaqueAndTolerance` | Resource / Integration | `Resource.WicLoaderTest.LoadJpegOpaqueAndTolerance` |
| WicLoader | `TestWicFailureNoLeak` | Resource / Integration | `Resource.WicLoaderTest.FailureNoLeak` |
| WicLoader | `TestWicUnicodePath` | Resource / Integration | `Resource.WicLoaderTest.UnicodePath` |
| WicLoader | `TestMixedIfclipAndIfsprite` | Sprite / Integration | `Sprite.SpriteMixedClip.IfclipIfspriteKeyingRevisionsAndValidation` |
| WicLoader | `TestMixedClipAndSpriteRollback` | Sprite / Integration | `Sprite.SpriteMixedClip.RollbackRecyclesImageAndAnimationSlots` |
| WicLoader | `TestRepeatedLoadReleaseLifecycle` | Resource / Integration | `Resource.WicLoaderTest.RepeatedLoadReleaseLifecycle` |
| Demo | `--smoke-test --backend=d3d12` | Demo / System | `Demo.Smoke.D3D12RealAssets`, `Demo.SmokeFailure.MissingAssetsReportPath/D3D12`, `Demo.SmokeFailure.CorruptAssetsReportPath/D3D12` |
| Demo | `--smoke-test --backend=ddraw` | Demo / System | `Demo.Smoke.DDrawRealAssets`, `Demo.SmokeFailure.MissingAssetsReportPath/DDraw`, `Demo.SmokeFailure.CorruptAssetsReportPath/DDraw` |

## 拆分时核对

- ASE 保留 88 × 110、32 位、11 帧、每帧 100 ms、三个标签范围及绿色键启用和禁用时的像素断言。集成层生成数据，真实文件与精灵行为在系统层复验。
- Timing 分开验证 FramePacer 边界与 App 包装接口。后者归 Platform Integration。保留双后端帧记录及 ASE 时长验证。
- Backend 保留回退、初始化清理、同步与调试层、像素回读、缓存失效、失败后丢弃及并发场景。
- WIC 保留 PNG 精确值、JPEG 容差、Unicode 路径、混合资源回滚及重复释放。两次 Demo 启动均须区分棋盘格与真实资源绘制。
