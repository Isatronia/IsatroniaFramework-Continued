#include "Memory/Factory.h"
#include "Support/MemoryAccess.h"
#include <gtest/gtest.h>
#include <barrier>
#include <thread>

namespace
{
    using Isatronia::Memory::IFMemory;
    using Isatronia::Memory::IFRootFactory;
    using Isatronia::Memory::IFFactoryBase;
    using Isatronia::Memory::Handle;
    using Isatronia::Memory::Detail::Access;
    using Value = std::int32_t;

    class Plain;
    struct Desc
    {
        using Factory = Plain;
        Value parameter;
        Value& observed;
    };

    class Plain
    {
    public:
        Plain(IFMemory& _M, const Desc& _D) : _mMemory(_M)
        {
            _D.observed = _D.parameter;
            if (0 > _D.parameter)
                throw _D.parameter;
        }

        Handle<Value> make(Value _V) const
        {
            return _mMemory.create<Value>(_V);
        }

    private:
        IFMemory& _mMemory;
    };

    struct Record
    {
        explicit Record(Value& _N) : mCount(_N)
        {
        }

        ~Record()
        {
            ++mCount;
        }

        Value& mCount;
    };

    class Derived;
    struct Empty
    {
        using Factory = Derived;
    };

    class Derived final : public IFFactoryBase
    {
    public:
        Derived(IFMemory& _M, const Empty&) : IFFactoryBase(_M)
        {
        }

        Handle<Record> make(Value& _N) const
        {
            return memory().create<Record>(_N);
        }
    };

    struct Missing {};
    struct Mismatch { using Factory = Plain; };

    template<class T> concept Accepted = requires(const IFRootFactory& root, const T& desc)
    {
        { root.create(desc) } -> std::same_as<typename T::Factory>;
    };
    static_assert(Accepted<Empty> && Accepted<Desc> && !Accepted<Missing> && !Accepted<Mismatch>);
    static_assert(!std::is_default_constructible_v<IFRootFactory>);

    TEST(Factory, IndependentInjection)
    {
        IFMemory a;
        IFMemory b;
        IFRootFactory left(a);
        IFRootFactory right(b);
        Value x = 0;
        Value y = 0;
        std::barrier start(2);
        std::thread one([&]
        {
            start.arrive_and_wait();
            EXPECT_THROW((void)left.create(Desc{ -1, x }), Value);
            EXPECT_EQ(-1, x);
            Plain factory = left.create(Desc{ 11, x });
            Handle<Value> h = factory.make(8);
            EXPECT_TRUE(Access::belongs(h, a));
            EXPECT_EQ(*factory.make(8), *h);
        });
        std::thread two([&]
        {
            start.arrive_and_wait();
            Handle<Value> h = right.create(Desc{ 12, y }).make(8);
            EXPECT_TRUE(Access::belongs(h, b));
            EXPECT_EQ(8, *h);
        });
        one.join();
        two.join();
        EXPECT_EQ(11, x);
        EXPECT_EQ(12, y);
        Plain direct(a, Desc{ 9, x });
        EXPECT_TRUE(Access::belongs(direct.make(4), a));
    }

    TEST(Factory, IndependentLifetimes)
    {
        Value deaths = 0;
        IFMemory memory;
        Handle<Record> held;
        {
            Derived factory = IFRootFactory(memory).create(Empty{});
            factory.make(deaths).reset();
            EXPECT_EQ(1, deaths);
            held = factory.make(deaths);
        }
        EXPECT_EQ(1, held->mCount);
        held.reset();
        EXPECT_EQ(2, deaths);
    }
}
