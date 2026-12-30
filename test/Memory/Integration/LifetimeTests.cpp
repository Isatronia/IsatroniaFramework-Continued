#include "Support/MemoryAccess.h"
#include <gtest/gtest.h>
#include <cstdlib>
#include <crtdbg.h>
#include <semaphore>
#include <thread>

namespace
{
    namespace D = Isatronia::Memory::Detail;
    using Isatronia::Memory::IFMemory;
    using Isatronia::Memory::Handle;
    using Value = std::int32_t;

    struct Gates
    {
        std::binary_semaphore reached{ 0 };
        std::binary_semaphore proceed{ 0 };
        Value deaths = 0;
    };

    class Paused
    {
    public:
        Paused(Gates& _G, bool _FAIL, Handle<Value> _CHILD) :
            _mGates(_G), _mChild(std::move(_CHILD))
        {
            pause();
            if (_FAIL)
                throw Value{ 17 };
        }

        ~Paused()
        {
            ++_mGates.deaths;
            pause();
            _mChild.reset();
        }

    private:
        void pause()
        {
            _mGates.reached.release();
            _mGates.proceed.acquire();
        }

    private:
        Gates& _mGates;
        Handle<Value> _mChild;
    };

    TEST(Lifetime, PendingAndReentrantRelease)
    {
        IFMemory memory;
        D::Access::limit(memory, 2);
        Gates gates;
        Handle<Value> child = memory.create<Value>(8);
        Handle<Paused> owner;
        for (bool _FAIL : { true, false })
        {
            Value error = 0;
            std::thread creator([&]
            {
                try
                {
                    owner = memory.create<Paused>(gates, _FAIL, child);
                }
                catch (Value code)
                {
                    error = code;
                }
            });
            gates.reached.acquire();
            D::Snapshot pending = D::Access::read(memory, 1, 71);
            EXPECT_EQ(71u, pending.manager);
            EXPECT_EQ(1u, pending.index);
            EXPECT_EQ(D::Phase::Constructing, pending.slot.phase);
            EXPECT_EQ(1u, pending.pending);
            EXPECT_EQ(0u, pending.slot.owners);
            EXPECT_EQ(2u, D::Access::read(memory).slot.owners);
            gates.proceed.release();
            creator.join();
            EXPECT_EQ(_FAIL ? 17 : 0, error);
            EXPECT_EQ(_FAIL ? D::Phase::Free : D::Phase::Alive, D::Access::read(memory, 1).slot.phase);
            EXPECT_EQ(1u, D::Access::read(memory, 1).slot.generation);
            EXPECT_EQ(0, gates.deaths);
        }
        child.reset();
        Handle<const Paused> last = owner;
        std::thread writer([&] { owner.reset(); });
        writer.join();
        EXPECT_EQ(1u, D::Access::read(memory, 1).slot.owners);
        std::thread reader([&] { last.reset(); });
        gates.reached.acquire();
        D::Snapshot retiring = D::Access::read(memory, 1);
        EXPECT_EQ(D::Phase::Retiring, retiring.slot.phase);
        EXPECT_EQ(1u, retiring.pending);
        EXPECT_EQ(0u, retiring.slot.owners);
        EXPECT_EQ(1u, retiring.slot.generation);
        EXPECT_THROW((void)memory.create<Value>(), std::length_error);
        gates.proceed.release();
        reader.join();
        EXPECT_EQ(1, gates.deaths);
        for (std::uint32_t i = 0; i < 2; ++i)
        {
            D::Snapshot row = D::Access::read(memory, i);
            EXPECT_EQ(D::Phase::Free, row.slot.phase);
            EXPECT_EQ(0u, row.pending);
            EXPECT_EQ(0u, row.slot.owners);
            EXPECT_EQ(2u, row.slot.generation);
        }
    }

    void ViolateLifetime()
    {
        _set_error_mode(_OUT_TO_STDERR);
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#ifdef _DEBUG
        _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
        IFMemory* memory = new IFMemory;
        Handle<Value> held = memory->create<Value>();
        delete memory;
        std::_Exit(41);
    }

    TEST(Lifetime, DiagnoseOutstandingOwner)
    {
#ifdef _DEBUG
        EXPECT_EXIT(ViolateLifetime(), ::testing::ExitedWithCode(3),
            "IFMemory live=1 owners=1 pending=0");
#else
        EXPECT_EXIT(ViolateLifetime(), ::testing::ExitedWithCode(41),
            "IFMemory live=1 owners=1 pending=0");
#endif
    }
}
