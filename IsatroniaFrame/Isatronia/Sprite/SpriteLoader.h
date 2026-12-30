#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include "Sprite.h"
#include "../Resource/RGBInfo.h"

namespace Isatronia::Sprite
{
	struct LoadOptions
	{
	public:
		bool hasTransparentKey = false;
		Resource::RGBAInfo transparentKey = Resource::RGBAInfo(0, 0, 0, 0);
	};

	struct SpriteLoadResult
	{
	public:
		std::unordered_map<std::string, Memory::Handle<Animation>> animations;
		std::string defaultClip;
		Rendering::ScaleMode scaleMode = Rendering::ScaleMode::Fixed;
	};

	namespace Detail
	{
		Memory::Handle<Sprite> PublishSprite(Memory::IFMemory& manager, SpriteLoadResult result);
	}
}
