#include "Support/MemoryAccess.h"
#include <gtest/gtest.h>
#include <array>
#include <atomic>
#include <barrier>
#include <random>
#include <thread>
#include <vector>

namespace
{
    namespace D = Isatronia::Memory::Detail;
    using Isatronia::Memory::IFMemory;
    using Isatronia::Memory::Handle;
    using Value = std::uint32_t;

    struct Cross
    {
        Cross(IFMemory& _OTHER, Value& _N, std::barrier<>* _SYNC = nullptr) :
            mOther(_OTHER), mDeaths(_N), mSync(_SYNC)
        {
        }

        ~Cross()
        {
            if (mSync)
            {
                mSync->arrive_and_wait();
                EXPECT_EQ(2u, D::Access::read(mOther).slot.owners);
            }
            ++mDeaths;
        }

        IFMemory& mOther;
        Value& mDeaths;
        std::barrier<>* mSync;
    };

    TEST(Concurrency, OppositeAssignments)
    {
        IFMemory a;
        IFMemory b;
        Value deathsA = 0;
        Value deathsB = 0;
        std::barrier sync(2);
        Handle<Cross> fromA = a.create<Cross>(b, deathsA);
        Handle<Cross> fromB = b.create<Cross>(a, deathsB);
        Handle<Cross> inA = a.create<Cross>(b, deathsA);
        Handle<Cross> inB = b.create<Cross>(a, deathsB);
        ASSERT_EQ(fromA.id(), fromB.id());
        ASSERT_EQ(inA.id(), inB.id());
        inA->mSync = &sync;
        inB->mSync = &sync;
        std::thread left([&] { sync.arrive_and_wait(); inA = fromB; });
        std::thread right([&] { sync.arrive_and_wait(); inB = fromA; });
        left.join();
        right.join();
        EXPECT_EQ(1u, deathsA);
        EXPECT_EQ(1u, deathsB);
        EXPECT_EQ(&*fromB, &*inA);
        EXPECT_EQ(&*fromA, &*inB);
        // Both incoming objects now have the same numeric ID across managers.
        std::thread swapA([&] { sync.arrive_and_wait(); inA = fromA; });
        std::thread swapB([&] { sync.arrive_and_wait(); inB = fromB; });
        swapA.join();
        swapB.join();
        EXPECT_EQ(&*fromA, &*inA);
        EXPECT_EQ(&*fromB, &*inB);
        EXPECT_EQ(2u, D::Access::read(a).slot.owners);
        EXPECT_EQ(2u, D::Access::read(b).slot.owners);
        fromA.reset();
        fromB.reset();
        inA.reset();
        inB.reset();
        EXPECT_EQ(2u, deathsA);
        EXPECT_EQ(2u, deathsB);
    }

    TEST(Concurrency, CrossPageStress)
    {
        constexpr Value seed = 847261;
        std::cout << "seed=" << seed << '\n';
        IFMemory memory;
        std::vector<Handle<Value>> pinned;
        for (Value i = 0; i < 513; ++i)
            pinned.push_back(memory.create<Value>(i));
        std::array<std::thread, 4> threads;
        std::barrier start(4);
        std::atomic<Value> errors = 0;
        for (Value t = 0; t < threads.size(); ++t)
        {
            threads[t] = std::thread([&, t]
            {
                std::mt19937 random(seed + t);
                std::array<Handle<const Value>, 128> local;
                start.arrive_and_wait();
                for (Value j = 0; j < 4096; ++j)
                {
                    Value index = random() % 513;
                    Handle<const Value>& copy = local[random() % local.size()];
                    copy = pinned[index];
                    if (*copy != index || &*copy != &*pinned[index])
                        ++errors;
                    if (random() & 1)
                        copy = memory.create<Value>(index);
                    if (*copy != index)
                        ++errors;
                }
            });
        }
        for (auto& _T : threads)
            _T.join();
        EXPECT_EQ(0u, errors.load()) << seed;
        Value capacity = D::Access::read(memory).capacity;
        for (Value i = 0; i < capacity; ++i)
        {
            D::Snapshot row = D::Access::read(memory, i);
            EXPECT_EQ(i < pinned.size() ? 1u : 0u, row.slot.owners);
            EXPECT_EQ(0u, row.pending);
            EXPECT_EQ(i < pinned.size() ? D::Phase::Alive : D::Phase::Free, row.slot.phase);
        }
    }
}
