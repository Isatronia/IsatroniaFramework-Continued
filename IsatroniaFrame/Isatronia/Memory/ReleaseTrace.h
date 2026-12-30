#pragma once

#ifdef ISATRONIA_TEST_CREATION_TRACE
#include "IFMemory.h"

namespace Isatronia::Memory::Detail
{
    // Install on the consuming thread. Called outside the manager lock before slot recycling.
    struct ReleaseTrace
    {
        virtual void destroyed(IFMemory& _M, ObjectID _ID, const std::type_info& _TYPE) noexcept = 0;
    };

    inline thread_local ReleaseTrace* g_releaseTrace = nullptr;
}
#endif
