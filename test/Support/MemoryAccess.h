#pragma once

#include "Memory/IFMemory.h"
#include <typeindex>
#include <vector>

namespace Isatronia::Memory::Detail
{
    struct Snapshot
    {
        std::uint32_t manager;
        std::uint32_t index;
        Slot slot;
        std::type_index type;
        std::uint32_t pending;
        std::uint32_t capacity;
        std::uint32_t cells;
    };

    struct Access
    {
        static void limit(IFMemory& _M, std::uint32_t _N, std::uint32_t _GEN = 2,
            std::uint32_t _COUNT = 2, std::pmr::memory_resource* _R = std::pmr::new_delete_resource())
        {
            _M._mLimit = _N;
            _M._mLastGeneration = _GEN;
            _M._mMaxOwners = _COUNT;
            _M._mResource = _R;
        }

        static Snapshot read(IFMemory& memory, std::uint32_t index = 0, std::uint32_t label = 0)
        {
            std::lock_guard<std::mutex> lock(memory._mMutex);
            Snapshot row{ label, index, {}, typeid(void), 0, memory._mCapacity, 0 };
            if (index < memory._mCapacity)
            {
                const Entry& entry = memory.lookup(Encode(index, 1));
                row.slot = entry.slot;
                if (entry.page)
                    row.type = *entry.page->type;
                row.pending = Phase::Constructing == row.slot.phase || Phase::Retiring == row.slot.phase;
            }
            for (Page* page = memory._mStorage; page; page = page->next)
                if (*page->type == row.type)
                    row.cells += g_pageSize;
            return row;
        }

        template<class T>
        static bool belongs(const Handle<T>& _H, const IFMemory& _M)
        {
            return &_M == _H._mOwner;
        }

        static void setCount(IFMemory& _M, ObjectID _ID, std::uint32_t _N)
        {
            _M.lookup(_ID).slot.owners = _N;
        }

        static void lastPage(IFMemory& _M)
        {
            _M._mCapacity = _M._mLimit - g_pageSize;
        }

        // Arrange only the order of two already free slots before replay.
        static void prefer(IFMemory& _M, std::uint32_t _I)
        {
            if (!_M._mCapacity)
            {
                Entry& entry = _M.reserve();
                _M.recycle(entry, Operation::Rollback);
            }
            Entry*& first = _M._mFree;
            if (first && first->index != _I && first->next && first->next->index == _I)
            {
                Entry* second = first->next;
                first->next = second->next;
                second->next = first;
                first = second;
            }
        }
    };
}
