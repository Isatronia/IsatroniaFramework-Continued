#include "Memory/Slot.h"
#include "Support/MemoryModel.h"
#include <gtest/gtest.h>
#include <cstdlib>
#include <fstream>
#include <string>

namespace
{
    namespace M = MemoryModel;
    namespace D = Isatronia::Memory::Detail;
    using M::Index;
    using M::Kind;
    using M::Result;
    using D::Action;
    using D::Operation;
    using D::Phase;

    std::ofstream Trace(const std::string& _FILE)
    {
        char* root = nullptr;
        std::size_t length = 0;
        _dupenv_s(&root, &length, "IF_MEMORY_TRACE");
        std::ofstream output;
        if (root)
        {
            output.open(std::string(root) + "/" + _FILE);
            std::free(root);
            EXPECT_TRUE(output.is_open());
        }
        return output;
    }

    TEST(Slot, TransitionTable)
    {
        using A = Action;
        constexpr A table[][6] = {
            { A::Construct, A::Reject, A::Reject, A::Reject, A::Reject, A::Reject },
            { A::Reject, A::Deliver, A::Return, A::Reject, A::Reject, A::Reject },
            { A::Reject, A::Reject, A::Reject, A::Retain, A::Destroy, A::Reject },
            { A::Reject, A::Reject, A::Reject, A::Reject, A::Drop, A::Reject },
            { A::Reject, A::Reject, A::Reject, A::Reject, A::Reject, A::Return }
        };
        constexpr Phase phases[]{ Phase::Free, Phase::Constructing, Phase::Alive, Phase::Alive, Phase::Retiring };
        constexpr std::uint32_t counts[]{ 0, 0, 1, 2, 0 };
        std::ofstream log = Trace("table.tsv");
        for (Index i = 0; i < 5; ++i)
            for (Index j = 0; j < 6; ++j)
            {
                D::Slot slot{ phases[i], 1, counts[i] };
                Action action = D::Advance(slot, static_cast<Operation>(j), 2, 2);
                EXPECT_EQ(table[i][j], action);
                if (Action::Reject == action)
                {
                    EXPECT_EQ(phases[i], slot.phase);
                    EXPECT_EQ(counts[i], slot.owners);
                    EXPECT_EQ(1u, slot.generation);
                }
                log << i << ' ' << j << ' ' << static_cast<Index>(action) << '\n';
            }
        D::Slot slot;
        for (Index i = 0; i < 4; ++i)
        {
            EXPECT_EQ(Action::Construct, D::Advance(slot, Operation::Reserve, 2, 2));
            EXPECT_EQ(Action::Return, D::Advance(slot, Operation::Rollback, 2, 2));
            EXPECT_EQ(1u, slot.generation);
        }
    }

    enum class Bug { None, Manager, Early, ReadOnly, IndexIgnored };

    D::Slot Convert(const M::State& _S, Index _I)
    {
        const M::Object& object = _S.objects[_I];
        return { static_cast<Phase>(object.stage), static_cast<std::uint32_t>(object.generation),
            static_cast<std::uint32_t>(std::popcount(static_cast<std::uint32_t>(M::Owners(_S, _I)))) };
    }

    bool Matches(const M::Graph& graph, const M::Edge& edge, Bug bug)
    {
        const M::State& start = graph.nodes[edge.source].state;
        const M::State& end = graph.nodes[edge.target].state;
        M::Operation op = edge.operation;
        D::Slot slots[]{ Convert(start, 0), Convert(start, 1) };
        Index handles[]{ M::Location(start, 0), M::Location(start, 1), M::Location(start, 2) };
        Index& target = handles[op.to];
        Result result = Result::Success;
        if (Kind::Reset > op.kind)
        {
            constexpr Operation commands[]{ Operation::Reserve, Operation::Publish,
                Operation::Rollback, Operation::Complete };
            if (Kind::Publish == op.kind && target >= 0)
                result = Result::Invalid;
            else
            {
                Action action = D::Advance(slots[op.from], commands[static_cast<Index>(op.kind)], 2, 2);
                if (Action::Reject == action)
                    result = Result::Invalid;
                if (Action::Deliver == action)
                    target = op.from;
            }
        }
        else if (Kind::Reset != op.kind && (start.readOnly & (1 << op.from))
            && !(start.readOnly & (1 << op.to)))
            result = Result::Invalid;
        else if (Kind::Reset == op.kind || op.from != op.to)
        {
            Index source = Kind::Reset == op.kind ? -1 : handles[op.from];
            bool alias = source == target;
            if (source >= 0 && target >= 0 && slots[source].generation == slots[target].generation
                && ((Bug::Manager == bug && M::Layout::Managers == graph.layout)
                    || (Bug::IndexIgnored == bug && M::Layout::Neighbors == graph.layout)))
                alias = true;
            if (Kind::Copy == op.kind && alias)
                result = Result::Success;
            else if (Kind::Copy == op.kind && source >= 0
                && !(Bug::ReadOnly == bug && (start.readOnly & (1 << op.to)))
                && Action::Reject == D::Advance(slots[source], Operation::Acquire, 2, 2))
                result = Result::Overflow;
            else
            {
                if (Kind::Move == op.kind)
                    handles[op.from] = -1;
                if (target >= 0 && Action::Destroy == D::Advance(slots[target], Operation::Release, 2, 2))
                {
                    result = Result::Destroy;
                    if (Bug::Early == bug)
                        D::Advance(slots[target], Operation::Complete, 2, 2);
                }
                target = source;
            }
        }

        for (Index h = 0; h < 3; ++h)
            if (handles[h] != M::Location(end, h))
                return false;
        for (Index i = 0; i < 2; ++i)
        {
            D::Slot expected = Convert(end, i);
            if (slots[i].owners != expected.owners || slots[i].phase != expected.phase
                || slots[i].generation != expected.generation)
                return false;
        }
        return result == edge.result;
    }

    Index Resolve(const M::State& _S, Index _H, Bug _BUG)
    {
        Index owner = M::Location(_S, _H);
        for (Index i = 0; i < 2; ++i)
            if ((i == owner || Bug::Manager == _BUG)
                && M::Stage::Live == _S.objects[i].stage
                && _S.objects[i].generation == _S.objects[owner].generation)
                return _S.objects[i].serial;
        return 0;
    }

    void CheckGraph(M::Layout layout)
    {
        M::Graph graph = M::Explore(layout);
        std::string name = std::to_string(static_cast<Index>(layout));
        std::ofstream edges = Trace(name + "-edges.tsv");
        std::ofstream nodes = Trace(name + "-nodes.tsv");
        std::ofstream failures = Trace(name + "-bugs.tsv");
        std::vector<std::vector<Index>> reverse(graph.nodes.size());
        std::vector<bool> drained(graph.nodes.size());
        std::vector<Index> queue;
        std::array<bool, 5> detected{};
        bool misread = false;
        std::ofstream reads = Trace(name + "-reads.tsv");
        for (Index i = 0; i < static_cast<Index>(graph.nodes.size()); ++i)
        {
            const M::Node& node = graph.nodes[i];
            if (M::Layout::Managers == layout)
                for (Index h = 0; h < 3; ++h)
                {
                    Index expected = node.state.holders[h];
                    if (!expected)
                        continue;
                    ASSERT_EQ(expected, Resolve(node.state, h, Bug::None));
                    if (!misread && expected != Resolve(node.state, h, Bug::Manager))
                    {
                        misread = true;
                        reads << i << ' ' << h << ' ' << expected << ' '
                            << Resolve(node.state, h, Bug::Manager);
                        for (Index _STEP : M::Path(graph, i))
                            reads << ' ' << _STEP;
                        reads << '\n';
                    }
                }
            nodes << i << ' ' << node.parentEdge;
            for (Index _FIELD : M::Key(node.state))
                nodes << ' ' << _FIELD;
            nodes << ' ' << node.state.created << '\n';
            if (M::Stage::Vacant == node.state.objects[0].stage
                && M::Stage::Vacant == node.state.objects[1].stage)
            {
                drained[i] = true;
                queue.push_back(i);
            }
        }
        Index id = 0;
        for (const auto& _E : graph.edges)
        {
            reverse[_E.target].push_back(_E.source);
            ASSERT_TRUE(Matches(graph, _E, Bug::None)) << name << " edge " << id;
            edges << id << ' ' << _E.source << ' ' << static_cast<Index>(_E.operation.kind)
                << ' ' << _E.operation.from << ' ' << _E.operation.to << ' '
                << static_cast<Index>(_E.result) << ' ' << _E.target << '\n';
            for (Index b = 1; b <= 4; ++b)
                if (!detected[b] && !Matches(graph, _E, static_cast<Bug>(b)))
                {
                    detected[b] = true;
                    failures << b;
                    for (Index _STEP : M::Path(graph, _E.source))
                        failures << ' ' << _STEP;
                    failures << ' ' << id << '\n';
                }
            ++id;
        }
        for (std::size_t i = 0; i < queue.size(); ++i)
            for (Index _P : reverse[queue[i]])
                if (!drained[_P])
                {
                    drained[_P] = true;
                    queue.push_back(_P);
                }
        EXPECT_EQ(graph.nodes.size(), queue.size());
        EXPECT_TRUE(detected[2] && detected[3]);
        EXPECT_EQ(M::Layout::Managers == layout, misread);
        EXPECT_EQ(M::Layout::Managers == layout, detected[1]);
        EXPECT_EQ(M::Layout::Neighbors == layout, detected[4]);
        std::cout << name << " states=" << queue.size() << " edges=" << id << '\n';
    }

    TEST(Slot, Single)
    {
        CheckGraph(M::Layout::Single);
    }

    TEST(Slot, Managers)
    {
        CheckGraph(M::Layout::Managers);
    }

    TEST(Slot, Neighbors)
    {
        CheckGraph(M::Layout::Neighbors);
    }
}
