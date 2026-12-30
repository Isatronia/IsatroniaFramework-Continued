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
        Node(Value& _N, Handle<Node> _CHILD = {}) : deaths(_N), child(std::move(_CHILD))
        {
        }

        ~Node()
        {
            ++deaths;
        }

        void write()
        {
            value = 5;
        }

        Value& deaths;
        Handle<Node> child;
        Value value = 1;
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
            Node* child = &*h->child;
            if (_MOVE)
                h = std::move(h->child);
            else
                h = h->child;
            ASSERT_EQ(child, &*h);
            EXPECT_EQ(1, deaths);
            Read read = h;
            h->write();
            Read moved = std::move(h);
            EXPECT_FALSE(h);
            EXPECT_EQ(&*read, &*moved);
            read.reset();
            EXPECT_EQ(5, moved->value);
            moved.reset();
            EXPECT_EQ(2, deaths);
        }
    }

    struct Pair
    {
        Pair(Read _A, Read _B, bool _FAIL) : first(std::move(_A)), second(std::move(_B))
        {
            if (_FAIL)
                throw Value{ 1 };
        }

        Read first;
        Read second;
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
            a->first.reset();
            EXPECT_EQ(_EXTERNAL ? 2u : 3u, Access::read(memory, 1).slot.owners);
            a.reset();
            EXPECT_EQ(1, b->first->child->value);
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
        EXPECT_EQ(5, retained->value);
        EXPECT_EQ(1u, Access::read(memory).slot.owners);
        retained.reset();
        EXPECT_EQ(1, deaths);
    }
}
