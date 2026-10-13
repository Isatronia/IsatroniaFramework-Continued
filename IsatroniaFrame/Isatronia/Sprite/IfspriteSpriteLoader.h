#pragma once

#include "SpriteLoader.h"

namespace Isatronia::Sprite
{
	class IfspriteSpriteLoader : public ISpriteLoader
	{
	public:
		SpriteLoadResult load(const std::filesystem::path& path, const SpriteLoadOptions& options = SpriteLoadOptions()) override;
		std::vector<std::string> getSupportedExtensions() const override;
	};
}