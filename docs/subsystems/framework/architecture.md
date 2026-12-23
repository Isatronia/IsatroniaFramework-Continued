# Framework

English | [中文](architecture.zh.md)

## Resource ownership

[IFMemory.h](../../../IsatroniaFrame/Isatronia/Framework/IFMemory.h) defines the resource pool. Call `IFResourceManager<T>::initialize` before looking up a factory. The first registration for a type wins. Use `setLoader` to replace its loader and check `isReadyToLoad` before loading from a path.

`MemoryBlock<T>` initializes each allocated object and assigns an ID. Releasing an active ID calls `finalize` on the object and makes both the ID and slot reusable. A later lookup by that ID may return a different object.

`ObserverPtr<T>` stores a borrowed pointer and a local validity flag. Releasing a resource does not update outstanding copies. Reacquire live objects by ID after pool storage moves, and discard both IDs and observers on release.

## Elapsed time

[Timer.cpp](../../../IsatroniaFrame/Isatronia/Framework/Timer.cpp) measures milliseconds with `GetTickCount64`. Use `reset` for the origin of `totalTime` and `sign` for the origin of `deltaTime`. Reading the delta leaves the mark unchanged. The stop flag does not subtract paused time from either reading.

## Shared utilities

[Utils.h](../../../IsatroniaFrame/Isatronia/Framework/Utils.h) groups window rectangles, pixel access and string helpers. Keep the source text alive while using views returned by `SplitKeyValue` or `Strip`.
