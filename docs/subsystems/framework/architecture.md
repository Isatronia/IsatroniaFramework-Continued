# Framework

English | [中文](architecture.zh.md)

## Resource ownership

[IFMemory.h](../../../IsatroniaFrame/Isatronia/Framework/IFMemory.h) defines the legacy Physics pool. For images, animations and sprites use [managed resources](../resource/migration.md). Call `IFResourceManager<T>::initialize` before looking up a factory. The first registration for a type wins. Use `setLoader` to replace its loader and check `isReadyToLoad` before loading from a path.

`MemoryBlock<T>` initializes each allocated object and assigns an ID. Releasing an active ID calls `finalize` on the object and makes both the ID and slot reusable. A later lookup by that ID may return a different object.

`ObserverPtr<T>` stores a borrowed pointer and a local validity flag. Releasing a resource does not update outstanding copies. Reacquire live objects by ID after pool storage moves, and discard both IDs and observers on release.

## Elapsed time

[Timer.cpp](../../../IsatroniaFrame/Isatronia/Framework/Timer.cpp) and `Timer.h` measure monotonic elapsed time with `std::chrono::steady_clock`. `Isatronia::Framework` defines the named aliases `Clock`, `TimePoint`, `Duration`, `Seconds`, `FloatSeconds`, `Milliseconds` and `Nanoseconds`.

`totalTime` and `deltaTime` are `const`, return `Duration` and subtract accumulated paused time between idempotent `stop` and `start` calls. Reading `deltaTime` leaves the mark unchanged. `sign` updates the delta mark; when stopped, it pins the mark at the stop timestamp and clears pending paused duration since the last sign. If `start` is later called, the ongoing pause duration from the stop timestamp until `start` is still excluded from `deltaTime`, so `deltaTime` remains zero while stopped and measures only active time elapsed after `start` resumes. `reset` clears the pause state and resets all origins. `frameBegin` records the frame start `TimePoint` returned by `frameBeginTime`. `pausedTime` returns `Duration` including ongoing paused duration while stopped, and `isStopped` reports the pause state.

`totalTime`, `deltaTime`, `pausedTime`, `reset`, `start`, `stop`, `sign` and `frameBegin` accept optional controllable `TimePoint` overloads defaulting to `Clock::now()`. `isStopped` and `frameBeginTime` take no time point.

## Shared utilities

[Utils.h](../../../IsatroniaFrame/Isatronia/Framework/Utils.h) groups window rectangles, pixel access and string helpers. Keep the source text alive while using views returned by `SplitKeyValue` or `Strip`.
