#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <vector>

namespace MemoryModel
{
    using Index = std::int32_t;
    enum class Layout { Single, Managers, Neighbors };
    enum class Stage { Vacant, Building, Live, Dying };
    enum class Kind { Reserve, Publish, Fail, Finish, Reset, Copy, Move };
    enum class Result { Invalid, Overflow, Success, Destroy };

    struct Object
    {
        Stage stage = Stage::Vacant;
        Index generation = 1;
        Index serial = 0;
    };

    struct State
    {
        std::array<Object, 2> objects{};
        std::array<Index, 3> holders{};
        Index created = 0;
        Index readOnly = 0;
    };

    struct Operation
    {
        Kind kind;
        Index from;
        Index to = 0;
    };

    struct Edge
    {
        Index source;
        Operation operation;
        Result result;
        Index target;
    };

    struct Node
    {
        State state;
        Index parentEdge;
    };

    struct Graph
    {
        Layout layout;
        std::vector<Node> nodes;
        std::vector<Edge> edges;
    };

    inline Index Width(Layout _L)
    {
        return Layout::Single == _L ? 1 : 2;
    }

    inline Index Owners(const State& _S, Index _I)
    {
        Index mask = 0;
        for (Index j = 0; j < 3; ++j)
            if (_S.objects[_I].serial && _S.objects[_I].serial == _S.holders[j])
                mask |= 1 << j;
        return mask;
    }

    inline Index Location(const State& _S, Index _H)
    {
        for (Index i = 0; i < 2; ++i)
            if (Owners(_S, i) & (1 << _H))
                return i;
        return -1;
    }

    // Serial numbers identify creations along a path. Only their owner sets
    // matter for future operations. Array positions retain manager and slot.
    inline std::array<Index, 7> Key(const State& _S)
    {
        std::array<Index, 7> key{ _S.readOnly };
        for (Index i = 0; i < 2; ++i)
        {
            key[1 + 3 * i] = static_cast<Index>(_S.objects[i].stage);
            key[2 + 3 * i] = _S.objects[i].generation;
            key[3 + 3 * i] = Owners(_S, i);
        }
        return key;
    }

    inline Result Apply(State& state, Operation op)
    {
        if (Kind::Reset > op.kind)
        {
            Object& object = state.objects[op.from];
            if (Kind::Reserve == op.kind && Stage::Vacant == object.stage)
            {
                object.stage = Stage::Building;
                object.serial = ++state.created;
            }
            else if (Kind::Publish == op.kind && Stage::Building == object.stage
                && !state.holders[op.to])
            {
                object.stage = Stage::Live;
                state.holders[op.to] = object.serial;
            }
            else if (Kind::Fail == op.kind && Stage::Building == object.stage)
                object.stage = Stage::Vacant;
            else if (Kind::Finish == op.kind && Stage::Dying == object.stage)
            {
                object.stage = Stage::Vacant;
                object.generation = 3 - object.generation;
            }
            else
                return Result::Invalid;
            return Result::Success;
        }

        Index old = Location(state, op.to);
        if (Kind::Reset == op.kind)
            state.holders[op.to] = 0;
        else
        {
            if ((state.readOnly & (1 << op.from)) && !(state.readOnly & (1 << op.to)))
                return Result::Invalid;
            if (op.from == op.to)
                return Result::Success;
            Index source = Location(state, op.from);
            if (Kind::Copy == op.kind && source >= 0 && old != source
                && 2 == std::popcount(static_cast<unsigned>(Owners(state, source))))
                return Result::Overflow;
            state.holders[op.to] = state.holders[op.from];
            if (Kind::Move == op.kind)
                state.holders[op.from] = 0;
        }
        if (old >= 0 && !Owners(state, old))
        {
            state.objects[old].stage = Stage::Dying;
            return Result::Destroy;
        }
        return Result::Success;
    }

    inline Graph Explore(Layout layout)
    {
        Graph graph{ layout };
        std::map<std::array<Index, 7>, Index> seen;
        auto intern = [&](const State& _S, Index _EDGE)
        {
            auto [it, inserted] = seen.emplace(Key(_S), static_cast<Index>(graph.nodes.size()));
            if (inserted)
                graph.nodes.push_back({ _S, _EDGE });
            return it->second;
        };
        for (Index mask = 0; mask < 8; ++mask)
            intern(State{ {}, {}, 0, mask }, -1);

        for (Index n = 0; n < static_cast<Index>(graph.nodes.size()); ++n)
        {
            auto visit = [&](Operation _OP)
            {
                State next = graph.nodes[n].state;
                Result result = Apply(next, _OP);
                Index target = intern(next, static_cast<Index>(graph.edges.size()));
                graph.edges.push_back({ n, _OP, result, target });
            };
            for (Index i = 0; i < Width(layout); ++i)
            {
                visit({ Kind::Reserve, i });
                visit({ Kind::Fail, i });
                visit({ Kind::Finish, i });
                for (Index h = 0; h < 3; ++h)
                    visit({ Kind::Publish, i, h });
            }
            for (Index h = 0; h < 3; ++h)
            {
                visit({ Kind::Reset, 0, h });
                for (Index j = 0; j < 3; ++j)
                {
                    visit({ Kind::Copy, j, h });
                    visit({ Kind::Move, j, h });
                }
            }
        }
        return graph;
    }

    inline std::vector<Index> Path(const Graph& _G, Index _N)
    {
        std::vector<Index> path;
        for (Index i = _G.nodes[_N].parentEdge; i >= 0;
            i = _G.nodes[_G.edges[i].source].parentEdge)
            path.push_back(i);
        return { path.rbegin(), path.rend() };
    }
}
