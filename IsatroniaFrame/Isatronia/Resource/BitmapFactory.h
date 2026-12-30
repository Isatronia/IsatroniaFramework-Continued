#pragma once

#include "Memory/Factory.h"
#include <filesystem>

namespace Isatronia::Resource
{
    class Image;
    class BitmapFactory;

    struct BitmapDesc
    {
        using Factory = BitmapFactory;
    };

    class BitmapFactory final : private Memory::IFFactoryBase
    {
    public:
        BitmapFactory(Memory::IFMemory& _M, const BitmapDesc&) noexcept : IFFactoryBase(_M)
        {
        }

        [[nodiscard]] Memory::Handle<Image> load(const std::filesystem::path& _PATH) const;
    };
}
