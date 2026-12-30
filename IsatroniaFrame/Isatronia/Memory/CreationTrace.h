#pragma once

#ifdef ISATRONIA_TEST_CREATION_TRACE
#include <array>
#include <memory_resource>
#include <typeinfo>

namespace Isatronia::Memory::Detail
{
    enum class CreationEvent { Decoded, Reserved, Published, RolledBack };

    enum class ImageFault { None, Opened, Converting, Initializing, Dimension, Stride, Buffer };

    // One synchronous test interval. Recording under the manager lock must never
    // allocate, call test code or retain an object. Count beyond capacity to fail comparisons.
    struct CreationTrace
    {
        const void* manager;
        const std::type_info& type;
        std::array<CreationEvent, 16> events{};
        std::size_t count = 0;
        bool failConstruction = false;
        ImageFault fault = ImageFault::None;
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource();
        std::size_t imageDestructions = 0;
        std::size_t bmpBytesRead = 0;
    };

    inline thread_local CreationTrace* g_creationTrace = nullptr;

    template<class T>
    inline void RecordCreation(const void* _M, CreationEvent _EVENT) noexcept
    {
        CreationTrace* trace = g_creationTrace;
        if (!trace || trace->manager != _M || trace->type != typeid(T))
            return;
        if (trace->count < trace->events.size())
            trace->events[trace->count] = _EVENT;
        ++trace->count;
    }
}
#endif
