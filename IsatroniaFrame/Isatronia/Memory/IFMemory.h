#pragma once

#include "Slot.h"
#include "CreationTrace.h"
#include <array>
#include <cstddef>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace Isatronia::Memory
{
    using ObjectID = std::uint32_t;
    template<class T> class Handle;

    namespace Detail
    {
        struct Access;
        inline constexpr ObjectID g_generationMask = 0xfff;
        inline constexpr ObjectID g_indexMask = 0xff000;
        inline constexpr ObjectID g_pageMask = 0xfff00000;
        inline constexpr std::uint32_t g_pageSize = 256;

        constexpr ObjectID Encode(std::uint32_t _INDEX, std::uint32_t _GEN) noexcept
        {
            return (_INDEX << 12) | _GEN;
        }

        constexpr std::uint32_t Index(ObjectID _ID) noexcept
        {
            return _ID >> 12;
        }

        struct Page
        {
            const std::type_info* type;
            Page* next;
            void (*dispose)(Page*, std::pmr::memory_resource*) noexcept;
            std::uint32_t available;
            std::uint32_t free[g_pageSize];
        };

        template<class T>
        struct Storage : Page
        {
            alignas(T) std::byte bytes[g_pageSize][sizeof(T)];
        };

        struct Entry
        {
            Slot slot;
            std::uint32_t index = 0;
            Entry* next = nullptr;
            Page* page = nullptr;
            std::uint32_t cell = 0;
            void* address = nullptr;
            void (*destroy)(void*) noexcept = nullptr;
        };
    }

    class IFMemory final
    {
    public:
        IFMemory() = default;
        IFMemory(const IFMemory&) = delete;
        IFMemory& operator=(const IFMemory&) = delete;
        ~IFMemory() noexcept;

        template<class T, class... Args>
        [[nodiscard]] Handle<T> create(Args&&... args)
        {
            static_assert(std::is_nothrow_destructible_v<T> && !std::is_array_v<T>
                && std::is_same_v<T, std::remove_cv_t<T>>);
            Detail::Entry* entry;
            {
                std::lock_guard<std::mutex> lock(_mMutex);
                entry = &reserve();
#ifdef ISATRONIA_TEST_CREATION_TRACE
                Detail::RecordCreation<T>(this, Detail::CreationEvent::Reserved);
#endif
                try
                {
                    attach<T>(*entry);
                }
                catch (...)
                {
                    recycle(*entry, Detail::Operation::Rollback);
#ifdef ISATRONIA_TEST_CREATION_TRACE
                    Detail::RecordCreation<T>(this, Detail::CreationEvent::RolledBack);
#endif
                    throw;
                }
            }

            T* object;
            try
            {
#ifdef ISATRONIA_TEST_CREATION_TRACE
                const Detail::CreationTrace* trace = Detail::g_creationTrace;
                if (trace && trace->manager == this && trace->type == typeid(T) && trace->failConstruction)
                    throw std::bad_alloc();
#endif
                object = std::construct_at(static_cast<T*>(entry->address), std::forward<Args>(args)...);
            }
            catch (...)
            {
                std::lock_guard<std::mutex> lock(_mMutex);
                recycle(*entry, Detail::Operation::Rollback);
#ifdef ISATRONIA_TEST_CREATION_TRACE
                Detail::RecordCreation<T>(this, Detail::CreationEvent::RolledBack);
#endif
                throw;
            }

            std::lock_guard<std::mutex> lock(_mMutex);
            entry->address = object;
            advance(*entry, Detail::Operation::Publish);
#ifdef ISATRONIA_TEST_CREATION_TRACE
            Detail::RecordCreation<T>(this, Detail::CreationEvent::Published);
#endif
            return Handle<T>(*this, Detail::Encode(entry->index, entry->slot.generation));
        }

    private:
        template<class T> friend class Handle;
        friend struct Detail::Access;
        using Directory = std::array<Detail::Entry, Detail::g_pageSize>;

        Detail::Entry& reserve();
        Detail::Entry& lookup(ObjectID _ID) const noexcept;
        Detail::Action advance(Detail::Entry& _E, Detail::Operation _OP) noexcept;
        void recycle(Detail::Entry& _E, Detail::Operation _OP) noexcept;
        void retain(ObjectID _ID);
        void release(ObjectID _ID) noexcept;

        template<class T>
        void attach(Detail::Entry& entry)
        {
            using Block = Detail::Storage<T>;
            Detail::Page* page = _mStorage;
            while (page && (!page->available || *page->type != typeid(T)))
                page = page->next;
            if (!page)
            {
                std::pmr::polymorphic_allocator<Block> allocator(_mResource);
                Block* block = allocator.allocate(1);
                page = ::new (static_cast<void*>(block)) Block;
                page->type = &typeid(T);
                page->next = _mStorage;
                page->dispose = [](Detail::Page* _P, std::pmr::memory_resource* _R) noexcept
                {
                    std::pmr::polymorphic_allocator<Block> alloc(_R);
                    alloc.delete_object(static_cast<Block*>(_P));
                };
                page->available = Detail::g_pageSize;
                for (std::uint32_t i = 0; i < page->available; ++i)
                    page->free[i] = i;
                _mStorage = page;
            }
            entry.page = page;
            entry.cell = page->free[--page->available];
            entry.address = static_cast<Block*>(page)->bytes[entry.cell];
            entry.destroy = [](void* _P) noexcept { std::destroy_at(static_cast<T*>(_P)); };
        }

    private:
        mutable std::mutex _mMutex;
        std::pmr::memory_resource* _mResource = std::pmr::new_delete_resource();
        std::array<Directory*, 4096> _mDirectory{};
        Detail::Page* _mStorage = nullptr;
        Detail::Entry* _mFree = nullptr;
        std::uint32_t _mCapacity = 0;
        std::uint32_t _mLimit = 1u << 20;
        std::uint32_t _mLastGeneration = Detail::g_generationMask;
        std::uint32_t _mMaxOwners = UINT32_MAX;
    };

    template<class T>
    class Handle final
    {
    public:
        Handle() noexcept = default;

        Handle(const Handle& _H) : _mOwner(_H._mOwner), _mId(_H._mId)
        {
            if (_mOwner)
                _mOwner->retain(_mId);
        }

        Handle(Handle&& _H) noexcept
        {
            swap(_H);
        }

        template<class U> requires std::is_same_v<T, const U>
        Handle(const Handle<U>& _H) : _mOwner(_H._mOwner), _mId(_H._mId)
        {
            if (_mOwner)
                _mOwner->retain(_mId);
        }

        template<class U> requires std::is_same_v<T, const U>
        Handle(Handle<U>&& _H) noexcept :
            _mOwner(std::exchange(_H._mOwner, nullptr)), _mId(std::exchange(_H._mId, 0))
        {
        }

        ~Handle() noexcept
        {
            if (_mOwner)
                _mOwner->release(_mId);
        }

        Handle& operator=(const Handle& _H)
        {
            return assign(_H);
        }

        template<class U> requires std::is_same_v<T, const U>
        Handle& operator=(const Handle<U>& _H)
        {
            return assign(_H);
        }

        Handle& operator=(Handle&& _H) noexcept
        {
            Handle(std::move(_H)).swap(*this);
            return *this;
        }

        template<class U> requires std::is_same_v<T, const U>
        Handle& operator=(Handle<U>&& _H) noexcept
        {
            Handle(std::move(_H)).swap(*this);
            return *this;
        }

        void reset() noexcept
        {
            Handle().swap(*this);
        }

        explicit operator bool() const noexcept
        {
            return nullptr != _mOwner;
        }

        [[nodiscard]] ObjectID id() const noexcept
        {
            return _mId;
        }

        T* operator->() const noexcept
        {
            return static_cast<T*>(_mOwner->lookup(_mId).address);
        }

        T& operator*() const noexcept
        {
            return *operator->();
        }

    private:
        friend class IFMemory;
        template<class U> friend class Handle;
        friend struct Detail::Access;

        Handle(IFMemory& _OWNER, ObjectID _ID) noexcept : _mOwner(&_OWNER), _mId(_ID)
        {
        }

        template<class U>
        Handle& assign(const Handle<U>& _H)
        {
            if (_mOwner != _H._mOwner || _mId != _H._mId)
                Handle(_H).swap(*this);
            return *this;
        }

        void swap(Handle& _H) noexcept
        {
            std::swap(_mOwner, _H._mOwner);
            std::swap(_mId, _H._mId);
        }

    private:
        IFMemory* _mOwner = nullptr;
        ObjectID _mId = 0;
    };
}
