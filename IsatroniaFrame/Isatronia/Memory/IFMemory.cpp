#include "IFMemory.h"
#include "ReleaseTrace.h"
#include <cassert>
#include <cstdio>
#include <stdexcept>

namespace Isatronia::Memory
{
    IFMemory::~IFMemory() noexcept
    {
        std::uint64_t owners = 0;
        std::uint32_t live = 0;
        std::uint32_t pending = 0;
        for (Directory* _PAGE : _mDirectory)
        {
            if (!_PAGE)
                continue;
            for (const Detail::Entry& _E : *_PAGE)
            {
                if (Detail::Phase::Free == _E.slot.phase)
                    continue;
                owners += _E.slot.owners;
                if (Detail::Phase::Alive == _E.slot.phase)
                    ++live;
                else
                    ++pending;
                std::fprintf(stderr, "IFMemory %p slot=%u phase=%u owners=%u\n",
                    static_cast<void*>(this), _E.index, static_cast<std::uint32_t>(_E.slot.phase), _E.slot.owners);
            }
        }
        if (live || owners || pending)
        {
            std::fprintf(stderr, "IFMemory live=%u owners=%llu pending=%u\n",
                live, static_cast<unsigned long long>(owners), pending);
            std::fflush(stderr);
            assert(false && "IFMemory lifetime violation");
        }
        while (_mStorage)
        {
            Detail::Page* page = _mStorage;
            _mStorage = page->next;
            page->dispose(page, _mResource);
        }
        std::pmr::polymorphic_allocator<Directory> allocator(_mResource);
        for (Directory* _PAGE : _mDirectory)
            if (_PAGE)
                allocator.delete_object(_PAGE);
    }

    Detail::Action IFMemory::advance(Detail::Entry& _E, Detail::Operation _OP) noexcept
    {
        return Detail::Advance(_E.slot, _OP, _mLastGeneration, _mMaxOwners);
    }

    Detail::Entry& IFMemory::reserve()
    {
        if (!_mFree)
        {
            if (_mCapacity == _mLimit)
                throw std::length_error("IFMemory directory exhausted");
            std::pmr::polymorphic_allocator<Directory> allocator(_mResource);
            Directory* page = allocator.new_object<Directory>();
            _mDirectory[_mCapacity / Detail::g_pageSize] = page;
            std::uint32_t count = _mLimit - _mCapacity;
            if (count > Detail::g_pageSize)
                count = Detail::g_pageSize;
            for (std::uint32_t i = count; i > 0; --i)
            {
                Detail::Entry& entry = (*page)[i - 1];
                entry.index = _mCapacity + i - 1;
                entry.next = _mFree;
                _mFree = &entry;
            }
            _mCapacity += count;
        }
        Detail::Entry& entry = *_mFree;
        _mFree = entry.next;
        entry.next = nullptr;
        advance(entry, Detail::Operation::Reserve);
        return entry;
    }

    void IFMemory::recycle(Detail::Entry& _E, Detail::Operation _OP) noexcept
    {
        if (_E.page)
            _E.page->free[_E.page->available++] = _E.cell;
        _E.page = nullptr;
        _E.address = nullptr;
        _E.destroy = nullptr;
        advance(_E, _OP);
        _E.next = _mFree;
        _mFree = &_E;
    }

    // A live owner pins both the directory entry and the cell. Pages never move.
    Detail::Entry& IFMemory::lookup(ObjectID _ID) const noexcept
    {
        return (*_mDirectory[_ID >> 20])[Detail::Index(_ID) & 255u];
    }

    void IFMemory::retain(ObjectID _ID)
    {
        std::lock_guard<std::mutex> lock(_mMutex);
        if (Detail::Action::Reject == advance(lookup(_ID), Detail::Operation::Acquire))
            throw std::overflow_error("IFMemory strong reference limit");
    }

    void IFMemory::release(ObjectID _ID) noexcept
    {
        Detail::Entry& entry = lookup(_ID);
        {
            std::lock_guard<std::mutex> lock(_mMutex);
            if (Detail::Action::Destroy != advance(entry, Detail::Operation::Release))
                return;
        }
        entry.destroy(entry.address);
#ifdef ISATRONIA_TEST_CREATION_TRACE
        if (Detail::g_releaseTrace)
            Detail::g_releaseTrace->destroyed(*this, _ID, *entry.page->type);
#endif
        std::lock_guard<std::mutex> lock(_mMutex);
        recycle(entry, Detail::Operation::Complete);
    }
}
