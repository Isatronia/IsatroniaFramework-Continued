#pragma once

#include "Memory/Factory.h"
#include <filesystem>

namespace Isatronia::Resource
{
    class Image;
    class WICImageFactory;

    struct WICImageDesc
    {
        using Factory = WICImageFactory;
    };

    class WICImageFactory final : private Memory::IFFactoryBase
    {
    public:
        WICImageFactory(Memory::IFMemory& _M, const WICImageDesc&) noexcept : IFFactoryBase(_M)
        {
        }

        [[nodiscard]] Memory::Handle<Image> load(const std::filesystem::path& _PATH) const;
    };
}
