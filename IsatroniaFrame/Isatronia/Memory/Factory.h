#pragma once

#include "IFMemory.h"
#include <concepts>

namespace Isatronia::Memory
{
    class IFFactoryBase
    {
    protected:
        explicit IFFactoryBase(IFMemory& _M) noexcept : _mMemory(_M)
        {
        }

        ~IFFactoryBase() = default;

        [[nodiscard]] IFMemory& memory() const noexcept
        {
            return _mMemory;
        }

    private:
        IFMemory& _mMemory;
    };

    class IFRootFactory final
    {
    public:
        explicit IFRootFactory(IFMemory& _M) noexcept : _mMemory(_M)
        {
        }

        template<class Desc>
            requires std::is_object_v<typename Desc::Factory>
                && std::constructible_from<typename Desc::Factory, IFMemory&, const Desc&>
        [[nodiscard]] typename Desc::Factory create(const Desc& _DESC) const
        {
            return typename Desc::Factory(_mMemory, _DESC);
        }

    private:
        IFMemory& _mMemory;
    };
}
