#include "Support/MemoryAccess.h"
#include "Support/MemoryModel.h"
#include <gtest/gtest.h>
#include <functional>
#include <semaphore>
#include <thread>

namespace
{
    namespace M = MemoryModel;
    namespace D = Isatronia::Memory::Detail;
    using Isatronia::Memory::IFMemory;
    using Isatronia::Memory::Handle;
    using M::Index;
    using M::Kind;

    // Each worker can park one constructor or destructor. Semaphore handoffs
    // serialize all observations with the corresponding user callback.
    class Worker
    {
    public:
        Worker() : _mThread([this]
        {
            for (;;)
            {
                _mStart.acquire();
                if (!_mWork)
                    return;
                _mWork();
                _mDone.release();
            }
        })
        {
        }

        ~Worker()
        {
            _mWork = {};
            _mStart.release();
            _mThread.join();
        }

        void run(std::function<void()> _F)
        {
            _mWork = std::move(_F);
            resume();
        }

        void pause()
        {
            _mDone.release();
            _mStart.acquire();
        }

        void resume()
        {
            _mStart.release();
            _mDone.acquire();
        }

    private:
        std::binary_semaphore _mStart{ 0 };
        std::binary_semaphore _mDone{ 0 };
        std::function<void()> _mWork;
        std::thread _mThread;
    };

    struct Control
    {
        Worker* worker = nullptr;
        bool fail = false;
        bool retiring = false;
        Index destination = 0;
        Index deaths = 0;
    };

    struct Item
    {
        Item(Control& _C, Index _N) : mControl(_C), mSerial(_N)
        {
            mControl.worker->pause();
            if (mControl.fail)
                throw mSerial;
        }

        ~Item()
        {
            ++mControl.deaths;
            if (mControl.retiring)
                mControl.worker->pause();
        }

        Control& mControl;
        Index mSerial;
    };

    class Replay
    {
    public:
        Replay(M::Layout _L, Index _MASK, Worker* _W) : _mLayout(_L), _mMask(_MASK)
        {
            for (Index i = 0; i < 2; ++i)
            {
                D::Access::limit(_mManagers[i], M::Layout::Neighbors == _L ? 2 : 1);
                _mControls[i].worker = &_W[i];
            }
        }

        ~Replay()
        {
            for (Index i = 0; i < M::Width(_mLayout); ++i)
            {
                D::Phase phase = row(i).slot.phase;
                if (D::Phase::Constructing == phase || D::Phase::Retiring == phase)
                {
                    _mControls[i].fail = true;
                    _mControls[i].worker->resume();
                }
                _mControls[i].retiring = false;
            }
        }

        bool step(const M::Edge& edge, const M::State& expected)
        {
            M::Operation op = edge.operation;
            if (Kind::Reserve == op.kind)
            {
                Control& control = _mControls[op.from];
                IFMemory& memory = manager(op.from);
                if (M::Layout::Neighbors == _mLayout)
                    D::Access::prefer(memory, op.from);
                control.fail = false;
                control.worker->run([this, &memory, &control, n = ++_mCreated]
                {
                    try
                    {
                        Handle<Item> h = memory.create<Item>(control, n);
                        if (readOnly(control.destination))
                            _mR[control.destination] = std::move(h);
                        else
                            _mW[control.destination] = std::move(h);
                    }
                    catch (Index value)
                    {
                        _mFailed = value;
                    }
                });
            }
            else if (Kind::Reset > op.kind)
            {
                Control& control = _mControls[op.from];
                control.destination = op.to;
                control.fail = Kind::Fail == op.kind;
                control.worker->resume();
                control.retiring = false;
                if (control.fail && _mFailed != _mSerial[op.from])
                    return false;
            }
            else if (M::Result::Destroy == edge.result)
            {
                Index i = _mLocation[op.to];
                Control& old = _mControls[i];
                old.retiring = true;
                old.worker->run([this, op] { assign(op); });
                if (++_mDeaths[i] != old.deaths)
                    return false;
            }
            else
            {
                bool overflow = false;
                try
                {
                    assign(op);
                }
                catch (const std::overflow_error&)
                {
                    overflow = true;
                }
                if (overflow != (M::Result::Overflow == edge.result))
                    return false;
            }
            return check(expected);
        }

    private:
        IFMemory& manager(Index _I)
        {
            return _mManagers[M::Layout::Managers == _mLayout ? _I : 0];
        }

        D::Snapshot row(Index _I)
        {
            return D::Access::read(manager(_I), M::Layout::Neighbors == _mLayout ? _I : 0,
                M::Layout::Managers == _mLayout ? _I : 0);
        }

        bool readOnly(Index _H) const
        {
            return 0 != (_mMask & (1 << _H));
        }

        template<class T, class U>
        void transfer(Handle<T>& _TO, Handle<U>& _FROM, Kind _K)
        {
            if (Kind::Move == _K)
                _TO = std::move(_FROM);
            else
                _TO = _FROM;
        }

        void assign(M::Operation _OP)
        {
            Index to = _OP.to;
            Index from = _OP.from;
            if (Kind::Reset == _OP.kind)
                readOnly(to) ? _mR[to].reset() : _mW[to].reset();
            else if (!readOnly(to))
                transfer(_mW[to], _mW[from], _OP.kind);
            else if (readOnly(from))
                transfer(_mR[to], _mR[from], _OP.kind);
            else
                transfer(_mR[to], _mW[from], _OP.kind);
        }

        template<class T>
        bool matches(const Handle<T>& _H, Index _I, Index _SERIAL)
        {
            if (_I < 0)
                return !_H && !_H.id();
            D::Snapshot snapshot = row(_I);
            return _H && D::Access::belongs(_H, manager(_I))
                && D::Encode(snapshot.index, snapshot.slot.generation) == _H.id()
                && _SERIAL == _H->mSerial;
        }

        bool check(const M::State& expected)
        {
            for (Index i = 0; i < M::Width(_mLayout); ++i)
            {
                D::Snapshot snapshot = row(i);
                const M::Object& object = expected.objects[i];
                _mSerial[i] = object.serial;
                if (static_cast<D::Phase>(object.stage) != snapshot.slot.phase
                    || object.generation != static_cast<Index>(snapshot.slot.generation)
                    || std::popcount(static_cast<std::uint32_t>(M::Owners(expected, i)))
                        != static_cast<Index>(snapshot.slot.owners)
                    || snapshot.pending != (M::Stage::Building == object.stage || M::Stage::Dying == object.stage)
                    || (M::Stage::Vacant != object.stage && (snapshot.type != typeid(Item)
                        || snapshot.cells != 256 || snapshot.capacity != (M::Layout::Neighbors == _mLayout ? 2u : 1u)))
                    || _mDeaths[i] != _mControls[i].deaths)
                    return false;
            }
            for (Index h = 0; h < 3; ++h)
            {
                Index i = _mLocation[h] = M::Location(expected, h);
                if (!(readOnly(h) ? matches(_mR[h], i, expected.holders[h])
                    : matches(_mW[h], i, expected.holders[h])))
                    return false;
            }
            return true;
        }

    private:
        M::Layout _mLayout;
        Index _mMask;
        Index _mCreated = 0;
        Index _mFailed = 0;
        Index _mSerial[2]{};
        Index _mLocation[3]{};
        Index _mDeaths[2]{};
        Control _mControls[2];
        IFMemory _mManagers[2];
        Handle<Item> _mW[3];
        Handle<const Item> _mR[3];
    };

    void ReplayGraph(M::Layout layout)
    {
        Worker workers[2];
        M::Graph graph = M::Explore(layout);
        Index replayed = 0;
        Index id = 0;
        for (const auto& _E : graph.edges)
        {
            if (M::Result::Invalid != _E.result)
            {
                M::State state{};
                state.readOnly = graph.nodes[_E.source].state.readOnly;
                Replay replay(layout, state.readOnly, workers);
                std::vector<Index> path = M::Path(graph, _E.source);
                path.push_back(id);
                for (Index _STEP : path)
                {
                    const M::Edge& step = graph.edges[_STEP];
                    ASSERT_EQ(step.result, M::Apply(state, step.operation));
                    ASSERT_TRUE(replay.step(step, state)) << "edge " << id << " step " << _STEP;
                }
                ++replayed;
            }
            ++id;
        }
        std::cout << "real=" << replayed << " model-only=" << id - replayed << '\n';
    }

    TEST(Replay, Single)
    {
        ReplayGraph(M::Layout::Single);
    }

    TEST(Replay, Managers)
    {
        ReplayGraph(M::Layout::Managers);
    }

    TEST(Replay, Neighbors)
    {
        ReplayGraph(M::Layout::Neighbors);
    }
}
