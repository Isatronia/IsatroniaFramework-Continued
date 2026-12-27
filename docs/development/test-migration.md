# Test migration map

English | [中文](test-migration.zh.md)

Use `test/<source>Tests.cpp` and the two Demo entries at `38382aa` as the baseline. Compare inputs, assertions, failure paths and cleanup for each branch against the [testing contract](testing.md). Destinations are proposals. A dash means unverified. Record assets, commands, results, limitations and log locations per configuration before and after migration. Enter all resulting IDs per row. Equal counts cannot establish equivalence. Freeze at acceptance. Remove both pages, seal and inbound links at the end of the next release cycle.

| Source | Original function or arguments | Proposed destination | Actual IDs |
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

## Checks when splitting

- Preserve ASE assertions for 88 × 110, 32 bits, 11 frames at 100 ms each, three tag ranges and pixels with the green key enabled and disabled. Generate integration data and recheck real files and sprite behavior at System level.
- Separate FramePacer boundaries from App wrappers in Timing. Assign the latter to Platform Integration. Retain frame records for both backends and ASE durations.
- Retain Backend fallback, initialization cleanup, synchronization and debug layer, pixel readback, cache invalidation, discard after failure and concurrency.
- Retain WIC exact PNG values, JPEG tolerance, Unicode paths, mixed resource rollback and repeated release. Distinguish checkerboard and real asset rendering on both Demo launches.
