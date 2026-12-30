#pragma once
#include "SpriteLoader.h"

namespace Isatronia::Sprite
{
	class IfspriteSpriteFactory;
	struct IfspriteSpriteDesc
	{
		using Factory = IfspriteSpriteFactory;
	};

	class IfspriteSpriteFactory final : private Memory::IFFactoryBase
	{
	public:
		IfspriteSpriteFactory(Memory::IFMemory& manager, const IfspriteSpriteDesc&) noexcept : IFFactoryBase(manager) {}
		Memory::Handle<Sprite> load(const std::filesystem::path& path) const;
	};
}
