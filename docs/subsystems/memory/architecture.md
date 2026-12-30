# Object lifetime

English | [中文](architecture.zh.md)

## Identity and storage

The standalone C++20 module `Isatronia::Memory` manages storage and lifetime for ordinary objects. Each noncopyable, immovable `IFMemory` has one directory shared by all types and stable, per-type storage pages. The [legacy resource pool](../framework/architecture.md) remains separate. Never bridge its IDs or observers to handles or give both systems ownership of the same object.

Identity combines the manager and a 32-bit `ObjectID`. Bits 31–20 select one of 4096 pages and bits 19–12 select one of 256 slots, both zero-based. Bits 11–0 cycle from 1 through 4095. Generation zero and ID zero are invalid. A recycled number may repeat. Neither a number nor a diagnostic snapshot grants access or extends lifetime.

Reserve a free slot before construction. Publish only on success with one strong owner. Directory exhaustion throws `std::length_error`. Allocation failure propagates `std::bad_alloc`. On any failure before publication, including allocation failure after reservation, return any slot reserved for this object without advancing its generation. Clear the failed operation’s pending actions and temporary references and propagate the original exception. Spare capacity may remain. Completed members unwind normally, including releases of published children. User side effects such as moving an external handle persist.

## Ownership and synchronization

Use `Handle<T>` for writable ownership. Copying adds one owner, moving empties the source. Both allow conversion to `Handle<const T>` only in that direction. Empty handles allow assignment, reset and destruction. Never dereference one. Self-assignment and copying between aliases do nothing. Moving between distinct aliases removes one owner. Assignment acquires the incoming value before releasing the old one, even for `h = h->child`. Exceeding the unsigned 32-bit count throws `std::overflow_error` without changing either operand.

The last release retires the object. Its nonthrowing destructor runs exactly once. Only completion advances the generation and permits reuse. The manager allocates no memory during release, including slot return. Each manager serializes state changes with one mutex and runs constructors and destructors outside it. Independent handles may manage lifetime concurrently. Synchronize conflicting access to a handle or object yourself. A read-only handle allows writable aliases. End a borrow before releasing its protecting owner. Framework ownership must be acyclic. Users must break their own cycles, including captures.

## Factories and shutdown

An App constructs its manager first and destroys it last. All managed objects in that App must belong to it. Mixing managers violates a precondition. Debug builds assert on readily detectable mismatches. Release gives no guarantees for violations. Standalone users may construct a root factory with their own manager and assign handles across managers.

Define a descriptor beside its factory in the same namespace with `using Factory = TestFactory;`. The two types may live in separate headers. Then `app.factory().create(desc)` returns that concrete type by value, constructed from the borrowed `IFMemory&` and descriptor. Missing aliases and incompatible constructors fail at compile time. The root neither stores results nor delegates its creation authority. Factory selection uses no registry, global App lookup or argument-dependent lookup. A concrete factory can compose the reference or inherit the optional `IFFactoryBase`. Framework factories retain only infrastructure dependencies. Users must keep any custom borrowed arguments alive.

A factory can outlive the root and a handle can outlive the factory while their dependencies remain valid. Before manager destruction, stop new work, join workers, end borrows and release all handles and factories. The destructor diagnoses live objects, strong references or pending actions in both configurations and asserts in Debug. There is no recovery guarantee after a lifetime violation.
