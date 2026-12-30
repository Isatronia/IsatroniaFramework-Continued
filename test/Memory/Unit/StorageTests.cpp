#include "Support/MemoryAccess.h"
#include <gtest/gtest.h>
#include <stdexcept>
#include <vector>

namespace
{
    namespace D = Isatronia::Memory::Detail;
    using D::Access;
    using Isatronia::Memory::IFMemory;
    using Isatronia::Memory::Handle;
    using Isatronia::Memory::ObjectID;
    using Value = std::int32_t;

    static_assert(4 == sizeof(ObjectID) && 4 == sizeof(D::Slot::owners));
    static_assert(0 == (D::g_pageMask & D::g_indexMask)
        && 0 == ((D::g_pageMask | D::g_indexMask) & D::g_generationMask));
    static_assert(UINT32_MAX == D::Encode(1048575, 4095));
    static_assert(256 == D::Index(D::Encode(256, 1)));
    static_assert(!std::is_constructible_v<Handle<Value>, ObjectID>);
    static_assert(!std::is_move_constructible_v<IFMemory> && !std::is_copy_constructible_v<IFMemory>);

    class Faults final : public std::pmr::memory_resource
    {
    private:
        void* do_allocate(std::size_t _N, std::size_t _A) override
        {
            if (++mAttempts >= mFail)
                throw std::bad_alloc();
            return std::pmr::new_delete_resource()->allocate(_N, _A);
        }

        void do_deallocate(void* _P, std::size_t _N, std::size_t _A) override
        {
            std::pmr::new_delete_resource()->deallocate(_P, _N, _A);
        }

        bool do_is_equal(const std::pmr::memory_resource& _R) const noexcept override
        {
            return this == &_R;
        }

    public:
        Value mAttempts = 0;
        Value mFail = INT32_MAX;
    };

    class alignas(128) Probe
    {
    public:
        explicit Probe(Value& _N, Value* _CALLS = nullptr) : _mCount(_N)
        {
            if (_CALLS)
                ++*_CALLS;
            ++_mCount;
        }

        Probe(const Probe&) = delete;

        ~Probe()
        {
            --_mCount;
        }

    private:
        Value& _mCount;
    };

    struct Parent
    {
        Handle<Probe> child;
    };

    void CheckFree(IFMemory& _M, std::uint32_t _I, std::uint32_t _GEN)
    {
        D::Snapshot row = Access::read(_M, _I);
        EXPECT_EQ(D::Phase::Free, row.slot.phase);
        EXPECT_EQ(_GEN, row.slot.generation);
        EXPECT_EQ(0u, row.slot.owners);
        EXPECT_EQ(0u, row.pending);
        EXPECT_EQ(typeid(void), row.type);
    }

    TEST(Storage, AllocationBeforeAndAfterLastReservation)
    {
        Faults faults;
        Value count = 0;
        IFMemory memory;
        Access::limit(memory, 2, 2, 2, &faults);
        faults.mFail = 1;
        EXPECT_THROW((void)memory.create<Value>(), std::bad_alloc);
        EXPECT_EQ(0u, Access::read(memory).capacity);
        faults.mFail = 4;
        Handle<Value> first = memory.create<Value>(7);
        Value* address = &*first;
        Value calls = 0;
        EXPECT_THROW((void)memory.create<Probe>(count, &calls), std::bad_alloc);
        EXPECT_EQ(0, calls);
        EXPECT_EQ(0, count);
        CheckFree(memory, 1, 1);
        faults.mFail = INT32_MAX;
        Handle<Probe> retry = memory.create<Probe>(count, &calls);
        EXPECT_EQ(1, calls);
        EXPECT_EQ(D::Encode(1, 1), retry.id());
        EXPECT_EQ(0u, reinterpret_cast<std::uintptr_t>(&*retry) % alignof(Probe));
        EXPECT_EQ(1, count);
        EXPECT_EQ(address, &*first);
        EXPECT_EQ(7, *first);
        EXPECT_EQ(1u, Access::read(memory).slot.owners);
    }

    struct Nested
    {
        Nested(IFMemory& _M, Value& _N) : mChild(_M.create<Probe>(_N))
        {
            throw Value{ 42 };
        }

        ~Nested()
        {
            ADD_FAILURE();
        }

        Handle<Probe> mChild;
    };

    TEST(Storage, NestedAllocationAndUnwinding)
    {
        Faults faults;
        Value count = 0;
        IFMemory memory;
        Access::limit(memory, 2, 2, 2, &faults);
        faults.mFail = 3;
        EXPECT_THROW((void)memory.create<Nested>(memory, count), std::bad_alloc);
        CheckFree(memory, 0, 1);
        CheckFree(memory, 1, 1);
        faults.mFail = INT32_MAX;
        try
        {
            (void)memory.create<Nested>(memory, count);
            FAIL();
        }
        catch (Value value)
        {
            EXPECT_EQ(42, value);
        }
        EXPECT_EQ(0, count);
        CheckFree(memory, 0, 1);
        CheckFree(memory, 1, 2);
    }

    TEST(Storage, ReleaseNeverAllocates)
    {
        Faults faults;
        Value count = 0;
        IFMemory memory;
        Access::limit(memory, 2, 2, 2, &faults);
        Handle<Probe> child = memory.create<Probe>(count);
        Handle<Probe> alias = child;
        Value before = faults.mAttempts;
        faults.mFail = 0;
        alias.reset();
        EXPECT_EQ(1u, Access::read(memory).slot.owners);
        EXPECT_EQ(1, count);
        child.reset();
        EXPECT_EQ(0, count);
        CheckFree(memory, 0, 2);
        EXPECT_EQ(before, faults.mAttempts);
        faults.mFail = INT32_MAX;
        child = memory.create<Probe>(count);
        EXPECT_EQ(2u, child.id());
        Handle<Parent> parent = memory.create<Parent>(std::move(child));
        before = faults.mAttempts;
        faults.mFail = 0;
        parent.reset();
        EXPECT_EQ(0, count);
        EXPECT_EQ(before, faults.mAttempts);
        CheckFree(memory, 0, 1);
        CheckFree(memory, 1, 2);
        faults.mFail = INT32_MAX;
        for (Value i = 0; i < 100; ++i)
        {
            child = memory.create<Probe>(count);
            parent = memory.create<Parent>(std::move(child));
            EXPECT_EQ(256u, Access::read(memory).cells);
            EXPECT_EQ(256u, Access::read(memory, 1).cells);
            parent.reset();
        }
        EXPECT_EQ(before, faults.mAttempts);
    }

    TEST(Storage, ProductionBoundaries)
    {
        IFMemory memory;
        std::cout << "ObjectID=" << sizeof(ObjectID) << " Handle=" << sizeof(Handle<Value>) << '\n';
        std::vector<Handle<Value>> values;
        values.push_back(memory.create<Value>(0));
        Value* first = &*values.front();
        for (Value i = 1; i < 257; ++i)
            values.push_back(memory.create<Value>(i));
        EXPECT_EQ(first, &*values.front());
        EXPECT_EQ(1u, values.front().id());
        EXPECT_EQ(0xff001u, values[255].id());
        EXPECT_EQ(0x100001u, values[256].id());
        Value* pinned = &*values[255];
        for (std::uint32_t i = 1; i <= 4095; ++i)
        {
            EXPECT_EQ(i, values.front().id());
            values.front().reset();
            values.front() = memory.create<Value>();
            EXPECT_EQ(pinned, &*values[255]);
            EXPECT_EQ(255, *pinned);
        }
        EXPECT_EQ(1u, values.front().id());
        values.front().reset();
        Handle<double> other = memory.create<double>(1.5);
        EXPECT_EQ(2u, other.id());
        Access::setCount(memory, other.id(), UINT32_MAX - 1);
        Handle<double> last = other;
        EXPECT_THROW((void)Handle<double>(last), std::overflow_error);
        EXPECT_EQ(UINT32_MAX, Access::read(memory).slot.owners);
        Access::setCount(memory, other.id(), 2);

        IFMemory high;
        Access::lastPage(high);
        std::array<Handle<Value>, 256> page;
        for (auto& _H : page)
            _H = high.create<Value>();
        EXPECT_EQ(0xfffff001u, page.back().id());
        EXPECT_THROW((void)high.create<Value>(), std::length_error);
    }
}
