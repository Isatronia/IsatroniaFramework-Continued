#include "Support/MemoryAccess.h"
#include <gtest/gtest.h>

namespace
{
    using Isatronia::Memory::IFMemory;
    using Isatronia::Memory::Handle;
    using Isatronia::Memory::Detail::Access;
    using Value = std::int32_t;

    struct Node
    {
        Node(Value& _N, Handle<Node> _CHILD = {}) : mDeaths(_N), mChild(std::move(_CHILD))
        {
        }

        ~Node()
        {
            ++mDeaths;
        }

        void write()
        {
            mValue = 5;
        }

        Value& mDeaths;
        Handle<Node> mChild;
        Value mValue = 1;
    };

    using Read = Handle<const Node>;
    using Write = Handle<Node>;
    template<class T> concept Writable = requires(T h) { h->write(); };
    static_assert(!Writable<Read> && Writable<Write>);
    static_assert(!std::is_constructible_v<Write, Read> && !std::is_assignable_v<Write&, Read>);
    static_assert(std::is_convertible_v<Write, Read> && std::is_assignable_v<Read&, Write>);

    TEST(Ownership, NestedSourceAndReadOnly)
    {
        for (bool _MOVE : { false, true })
        {
            Value deaths = 0;
            IFMemory memory;
            Write h = memory.create<Node>(deaths, memory.create<Node>(deaths));
            Node* child = &*h->mChild;
            if (_MOVE)
                h = std::move(h->mChild);
            else
                h = h->mChild;
            ASSERT_EQ(child, &*h);
            EXPECT_EQ(1, deaths);
            Read read = h;
            h->write();
            Read moved = std::move(h);
            EXPECT_FALSE(h);
            EXPECT_EQ(&*read, &*moved);
            read.reset();
            EXPECT_EQ(5, moved->mValue);
            moved.reset();
            EXPECT_EQ(2, deaths);
        }
    }

    struct Pair
    {
        Pair(Read _A, Read _B, bool _FAIL) : mFirst(std::move(_A)), mSecond(std::move(_B))
        {
            if (_FAIL)
                throw Value{ 1 };
        }

        Read mFirst;
        Read mSecond;
    };

    TEST(Ownership, SharedAndRepeatedChild)
    {
        for (bool _EXTERNAL : { false, true })
        {
            Value deaths = 0;
            IFMemory memory;
            Write leaf = memory.create<Node>(deaths);
            Write child = memory.create<Node>(deaths, std::move(leaf));
            Handle<Pair> a = memory.create<Pair>(child, child, false);
            EXPECT_THROW((void)memory.create<Pair>(child, child, true), Value);
            EXPECT_EQ(3u, Access::read(memory, 1).slot.owners);
            Handle<Pair> b = memory.create<Pair>(child, Read{}, false);
            if (_EXTERNAL)
                child.reset();
            a->mFirst.reset();
            EXPECT_EQ(_EXTERNAL ? 2u : 3u, Access::read(memory, 1).slot.owners);
            a.reset();
            EXPECT_EQ(1, b->mFirst->mChild->mValue);
            b.reset();
            EXPECT_EQ(_EXTERNAL ? 2 : 0, deaths);
            child.reset();
            EXPECT_EQ(2, deaths);
        }
    }

    struct SideEffect
    {
        SideEffect(Write _H, Value& _V)
        {
            _H->write();
            _V = 7;
            throw Value{ 9 };
        }
    };

    TEST(Ownership, ExternalChangesPersist)
    {
        Value deaths = 0;
        Value external = 0;
        IFMemory memory;
        Write source = memory.create<Node>(deaths);
        Read retained = source;
        EXPECT_THROW((void)memory.create<SideEffect>(std::move(source), external), Value);
        EXPECT_FALSE(source);
        EXPECT_EQ(7, external);
        EXPECT_EQ(5, retained->mValue);
        EXPECT_EQ(1u, Access::read(memory).slot.owners);
        retained.reset();
        EXPECT_EQ(1, deaths);
    }
}
