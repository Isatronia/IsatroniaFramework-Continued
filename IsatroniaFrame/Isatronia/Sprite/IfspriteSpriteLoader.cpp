#include "IfspriteSpriteLoader.h"

#include "AseSpriteLoader.h"
#include "../Framework/Utils.h"
#include "../Framework/Macro.h"
#include "../Resource/Animation.h"
#include "../Resource/Image.h"
#include "../Exceptions/Exception.h"

#include <cctype>
#include <exception>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <utility>

namespace Isatronia::Sprite
{
	namespace
	{
		int hexValue(char value)
		{
			if ( '0' <= value && value <= '9' )
			{
				return value - '0';
			}
			if ( 'a' <= value && value <= 'f' )
			{
				return value - 'a' + 10;
			}
			if ( 'A' <= value && value <= 'F' )
			{
				return value - 'A' + 10;
			}
			return -1;
		}

		bool parseTransparentKey(const std::string& value, Resource::RGBAInfo& key)
		{
			if ( 9 != value.size() || '#' != value[0] )
			{
				throw std::runtime_error("TransparentKeyRGB must use #RRGGBBAA format.");
			}
			unsigned char channels[4];
			for ( size_t index = 0; index < 4; ++index )
			{
				int high = hexValue(value[1 + index * 2]);
				int low = hexValue(value[1 + index * 2 + 1]);
				if ( 0 > high || 0 > low )
				{
					throw std::runtime_error("TransparentKeyRGB contains a non-hexadecimal character.");
				}
				channels[index] = static_cast<unsigned char>(( high << 4 ) | low);
			}
			key = Resource::RGBAInfo(channels[0], channels[1], channels[2], channels[3]);
			return true;
		}

		bool isTransparentKey(const Resource::RGBAInfo& pixel, const SpriteLoadOptions& options)
		{
			if ( !options.hasTransparentKey )
			{
				return false;
			}
			return (options.transparentKey.r == pixel.r &&
				options.transparentKey.g == pixel.g &&
				options.transparentKey.b == pixel.b &&
				options.transparentKey.a == pixel.a);
		}

		void applyTransparentKey(Resource::Animation& animation, const SpriteLoadOptions& options)
		{
			if ( !options.hasTransparentKey )
			{
				return;
			}
			const std::vector<size_t>& clip = animation.getClip();
			for ( size_t clipIndex = 0; clipIndex < clip.size(); ++clipIndex )
			{
				Resource::Image& image = *Resource::ImageManager::get(clip[clipIndex]);
				const std::vector<Resource::RGBAInfo>& pixels = image.getImage();
				for ( size_t pixelIndex = 0; pixelIndex < pixels.size(); ++pixelIndex )
				{
					Resource::RGBAInfo& pixel = image[pixelIndex];
					if ( isTransparentKey(pixel, options) )
					{
						pixel = Resource::RGBAInfo(0, 0, 0, 0);
					}
				}
			}
			return;
		}
	}

	SpriteLoadResult IfspriteSpriteLoader::load(const std::filesystem::path& path, const SpriteLoadOptions& /*options*/)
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
		SpriteLoadOptions configOptions;
		std::unordered_map<std::string, size_t> loadedAnimations;
		bool hasSprite = false;
		bool hasClip = false;
		std::string spritePath = "";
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
						continue;
					}
					if ( "TransparentKeyRGB" == key )
					{
						parseTransparentKey(val, configOptions.transparentKey);
						configOptions.hasTransparentKey = true;
						continue;
					}
					if ( "sprite" == key )
					{
						hasSprite = true;
						spritePath = val;
						continue;
					}
					continue;
				}
				if ( 2 == keys.size() )
				{
					if ( "clip" == keys[0] )
					{
						if ( hasSprite )
						{
							throw std::runtime_error("Ifsprite config cannot mix sprite and clip keys.");
						}
						hasClip = true;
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

		if ( hasSprite && hasClip )
		{
			for ( auto [name, animId] : loadedAnimations )
			{
				AnimationManager::release(animId);
			}
			throw std::runtime_error("Ifsprite config cannot mix sprite and clip keys.");
		}

		if ( hasSprite )
		{
			fs::path spriteFile(spritePath);
			std::string extension = Framework::ToLower(spriteFile.extension().string());
			if ( ".ase" != extension && ".aseprite" != extension )
			{
				throw std::runtime_error("sprite key must point to an .ase or .aseprite file.");
			}
			AseSpriteLoader aseLoader;
			return aseLoader.load(spriteFile, configOptions);
		}

		if ( loadedAnimations.empty() )
		{
			throw std::runtime_error("Ifsprite file contains no animation clips.");
		}

		if ( configOptions.hasTransparentKey )
		{
			for ( auto [name, animId] : loadedAnimations )
			{
				applyTransparentKey(*AnimationManager::get(animId), configOptions);
			}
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