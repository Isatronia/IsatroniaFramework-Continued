#include "IfspriteSpriteLoader.h"

#include "AseSpriteLoader.h"
#include "../Framework/Utils.h"
#include "../Resource/Animation.h"
#include "../Resource/Image.h"

#include <fstream>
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

		void parseTransparentKey(const std::string& value, Resource::RGBAInfo& key)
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
		}

		bool isTransparentKey(const Resource::RGBAInfo& pixel, const LoadOptions& options)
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

		void applyTransparentKey(Resource::Animation& animation, const LoadOptions& options)
		{
			if ( !options.hasTransparentKey )
			{
				return;
			}
			for (const auto& frame : animation.getClip())
			{
				Resource::Image& image = *frame;
				const std::vector<Resource::RGBAInfo>& pixels = image.getImage();
				const __int32 expectedCount = image.getImageInfo().getPixelCount();
				const size_t pixelCount = pixels.size();
				if ( 0 > expectedCount || static_cast<size_t>(expectedCount) != pixelCount )
				{
					throw std::runtime_error("Image pixel buffer size does not match image metadata.");
				}
				bool modified = false;
				for ( size_t pixelIndex = 0; pixelIndex < pixelCount; ++pixelIndex )
				{
					Resource::RGBAInfo& pixel = image[pixelIndex];
					if ( isTransparentKey(pixel, options) )
					{
						pixel = Resource::RGBAInfo(0, 0, 0, 0);
						modified = true;
					}
				}
				if ( modified )
				{
					image.setLoadState(true);
				}
			}
			return;
		}
	}

	Memory::Handle<Sprite> IfspriteSpriteFactory::load(const std::filesystem::path& path) const
	{
		using Rendering::ScaleMode;
		if (Framework::ToLower(path.extension().string()) != ".ifsprite")
			throw std::runtime_error("Expected .ifsprite");
		std::ifstream file(path);
		if ( !file )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}

		SpriteLoadResult result;
		result.scaleMode = ScaleMode::Fixed;
		LoadOptions configOptions;
		bool hasSprite = false;
		bool hasClip = false;
		std::string spritePath = "";
		std::string line = "";
		while ( std::getline(file, line) )
		{
			auto [key, v] = Framework::SplitKeyValue(line);
			auto keys = Framework::SplitString(Framework::Strip(key), ' ');
			std::string val = Framework::MakeString(Framework::Strip(v));
			if ( 1 == keys.size() )
			{
				if ( "mode" == keys[0] )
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
				if ( "TransparentKeyRGB" == keys[0] )
				{
					parseTransparentKey(val, configOptions.transparentKey);
					configOptions.hasTransparentKey = true;
					continue;
				}
				if ( "sprite" == keys[0] )
				{
					if ( hasClip )
					{
						throw std::runtime_error("Ifsprite config cannot mix sprite and clip keys.");
					}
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
					result.animations.insert_or_assign(keys[1], Resource::Detail::LoadClip(memory(), val));
				}
			}
		}
		if (file.bad())
			throw std::runtime_error("Error reading sprite config.");
		if (hasSprite)
			return Detail::PublishSprite(memory(), Detail::LoadAse(memory(), spritePath, configOptions));
		if (result.animations.empty())
			throw std::runtime_error("Ifsprite file contains no animation clips.");
		if (configOptions.hasTransparentKey)
			for (const auto& entry : result.animations)
				applyTransparentKey(*entry.second, configOptions);
		return Detail::PublishSprite(memory(), std::move(result));
	}
}
