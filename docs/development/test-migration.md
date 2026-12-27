# Test migration map

English | [中文](test-migration.zh.md)

Use `test/<source>Tests.cpp` and the two Demo entries at `38382aa` as the baseline. Compare inputs, assertions, failure paths and cleanup for each branch against the [testing contract](testing.md). Destinations are proposals. A dash means unverified. Record assets, commands, results, limitations and log locations per configuration before and after migration. Enter all resulting IDs per row. Equal counts cannot establish equivalence. Freeze at acceptance. Remove both pages, seal and inbound links at the end of the next release cycle.

| Source | Original function or arguments | Proposed destination | Actual IDs |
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

## Checks when splitting

- Preserve ASE assertions for 88 × 110, 32 bits, 11 frames at 100 ms each, three tag ranges and pixels with the green key enabled and disabled. Generate integration data and recheck real files and sprite behavior at System level.
- Separate FramePacer boundaries from App wrappers in Timing. Assign the latter to Platform Integration. Retain frame records for both backends and ASE durations.
- Retain Backend fallback, initialization cleanup, synchronization and debug layer, pixel readback, cache invalidation, discard after failure and concurrency.
- Retain WIC exact PNG values, JPEG tolerance, Unicode paths, mixed resource rollback and repeated release. Distinguish checkerboard and real asset rendering on both Demo launches.
