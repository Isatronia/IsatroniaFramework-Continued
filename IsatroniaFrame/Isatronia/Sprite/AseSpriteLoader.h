#pragma once

#include "SpriteLoader.h"

namespace Isatronia::Sprite
{
	class AseSpriteLoader : public ISpriteLoader
	{
	public:
		SpriteLoadResult load(const std::filesystem::path& path) override;
		std::vector<std::string> getSupportedExtensions() const override;
	};
}