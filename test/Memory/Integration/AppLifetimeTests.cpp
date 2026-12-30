#include "Isatronia/Platform/App.h"
#include "Support/MemoryAccess.h"
#include "Support/TestBackend.h"
#include <gtest/gtest.h>
#include <semaphore>
#include <thread>

namespace
{
    using Isatronia::Windows::App;
    using Isatronia::Memory::IFMemory;
    using Isatronia::Memory::Handle;
    namespace D = Isatronia::Memory::Detail;
    using Value = std::int32_t;

    class UserFactory;
    struct Options
    {
        using Factory = UserFactory;
    };

    struct Object
    {
        explicit Object(Value& _N) : mDeaths(_N)
        {
        }

        ~Object()
        {
            ++mDeaths;
        }

        Value& mDeaths;
        Value mValue = 27;
    };

    class UserFactory
    {
    public:
        UserFactory(IFMemory& _M, const Options&) : mMemory(_M)
        {
        }

        Handle<Object> make(Value& _N) const
        {
            return mMemory.create<Object>(_N);
        }

    public:
        IFMemory& mMemory;
    };

    class TestApp final : public App
    {
    public:
        TestApp(Value& _N, bool _FAIL) :
            App(nullptr, std::make_unique<Isatronia::TestSupport::TestBackend>()),
            _mObject(factory().create(Options{}).make(_N))
        {
            EXPECT_EQ(1u, _mObject.id());
            if (_FAIL)
                throw Value{ 29 };
        }

        Handle<const Object> take()
        {
            return std::move(_mObject);
        }

    private:
        void draw(const Isatronia::Framework::Timer&) override
        {
        }

    private:
        Handle<Object> _mObject;
    };

    TEST(AppLifetime, DrainWorkerBeforeShutdown)
    {
        Value deaths = 0;
        for (Value i = 0; i < 2; ++i)
        {
            TestApp app(deaths, false);
            IFMemory& memory = app.factory().create(Options{}).mMemory;
            EXPECT_EQ(&memory, &app.factory().create(Options{}).mMemory);
            std::binary_semaphore started(0);
            std::binary_semaphore stop(0);
            std::thread worker([held = app.take(), &started, &stop]
            {
                started.release();
                stop.acquire();
                EXPECT_EQ(27, held->mValue);
            });
            started.acquire();
            D::Snapshot live = D::Access::read(memory);
            EXPECT_EQ(1u, live.slot.owners);
            EXPECT_EQ(D::Phase::Alive, live.slot.phase);
            EXPECT_EQ(0u, live.pending);
            EXPECT_EQ(i, deaths);
            stop.release();
            worker.join();
            D::Snapshot drained = D::Access::read(memory);
            EXPECT_EQ(D::Phase::Free, drained.slot.phase);
            EXPECT_EQ(0u, drained.slot.owners);
            EXPECT_EQ(0u, drained.pending);
            EXPECT_EQ(i + 1, deaths);
        }
        EXPECT_EQ(nullptr, App::getApp());
    }

    TEST(AppLifetime, UnwindAndRestart)
    {
        Value deaths = 0;
        EXPECT_THROW((void)TestApp(deaths, true), Value);
        EXPECT_EQ(nullptr, App::getApp());
        EXPECT_EQ(1, deaths);
        {
            TestApp app(deaths, false);
            EXPECT_THROW(app.initialize(), std::runtime_error);
            EXPECT_EQ(nullptr, app.getMainWnd());
            EXPECT_EQ(1, deaths);
        }
        EXPECT_EQ(nullptr, App::getApp());
        EXPECT_EQ(2, deaths);
        {
            TestApp next(deaths, false);
            EXPECT_EQ(&next, App::getApp());
        }
        EXPECT_EQ(3, deaths);
        EXPECT_EQ(nullptr, App::getApp());
    }
}
