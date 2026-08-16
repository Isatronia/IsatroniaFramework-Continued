#include "IfspriteSpriteLoader.h"

#include "../Framework/Utils.h"
#include "../Framework/Macro.h"
#include "../Resource/Animation.h"
#include "../Exceptions/Exception.h"

#include <exception>
#include <fstream>
#include <memory>
#include <utility>

namespace Isatronia::Sprite
{
	SpriteLoadResult IfspriteSpriteLoader::load(const std::filesystem::path& path)
	{
		namespace fs = std::filesystem;
		using Isatronia::Rendering::ScaleMode;
		using Resource::AnimationManager;

		if ( !fs::exists(path) )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}
		std::ifstream file = std::ifstream(path);
		if ( !file )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}

		SpriteLoadResult result;
		result.scaleMode = ScaleMode::Fixed;
		std::unordered_map<std::string, size_t> loadedAnimations;
		std::string line = "";
		try
		{
			while ( std::getline(file, line) )
			{
				auto [key, v] = Framework::SplitKeyValue(line);
				auto keys = Framework::SplitString(key, ' ');
				std::string val = Framework::MakeString(Framework::Strip(v));
				if ( 1 == keys.size() )
				{
					if ( "mode" == key )
					{
						if ( "fixed" == val )
						{
							result.scaleMode = ScaleMode::Fixed;
							continue;
						}
						if ( "strech" == val )
						{
							result.scaleMode = ScaleMode::Stretch;
							continue;
						}
						if ( "repeat" == val )
						{
							result.scaleMode = ScaleMode::Repeat;
						}
					}
					continue;
				}
				if ( 2 == keys.size() )
				{
					if ( "clip" == keys[0] )
					{
						if ( !AnimationManager::isReadyToLoad() )
						{
							AnimationManager::setLoader(std::make_unique<Resource::AnimationLoader>());
						}
						auto [animid, anim] = AnimationManager::load(val);
						loadedAnimations[keys[1]] = animid;
						continue;
					}
					continue;
				}
			}
		}
		catch ( ... )
		{
			for ( auto [name, animId] : loadedAnimations )
			{
				AnimationManager::release(animId);
			}
			throw;
		}

		if ( loadedAnimations.empty() )
		{
			throw std::runtime_error("Ifsprite file contains no animation clips.");
		}
		result.animations = std::move(loadedAnimations);
		result.defaultClip = result.animations.begin()->first;
		return result;
	}

	std::vector<std::string> IfspriteSpriteLoader::getSupportedExtensions() const
	{
		std::vector<std::string> extensions;
		extensions.push_back(".ifsprite");
		return extensions;
	}
}