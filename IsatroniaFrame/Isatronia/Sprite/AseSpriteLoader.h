#pragma once
#include "SpriteLoader.h"

namespace Isatronia::Sprite
{
	class AseSpriteFactory;
	struct AseSpriteDesc
	{
		using Factory = AseSpriteFactory;
	};

	class AseSpriteFactory final : private Memory::IFFactoryBase
	{
	public:
		AseSpriteFactory(Memory::IFMemory& manager, const AseSpriteDesc&) noexcept : IFFactoryBase(manager) {}
		Memory::Handle<Sprite> load(const std::filesystem::path& path, const LoadOptions& options = {}) const;
	};
	namespace Detail
	{
		SpriteLoadResult LoadAse(Memory::IFMemory& manager, const std::filesystem::path& path,
			const LoadOptions& options);
	}
}
