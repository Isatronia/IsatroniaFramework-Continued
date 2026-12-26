#include "AseSpriteLoader.h"

#include "../Resource/AseLoader.h"
#include "../Resource/Animation.h"
#include "../Resource/Image.h"
#include "../Resource/ImageInfo.h"
#include "../Resource/RGBInfo.h"

#include <chrono>
#include <stdexcept>
#include <utility>

namespace Isatronia::Sprite
{
	SpriteLoadResult AseSpriteLoader::load(const std::filesystem::path& path, const SpriteLoadOptions& options)
	{
		namespace fs = std::filesystem;
		using Resource::AseLoader;
		using Resource::AseDocument;
		using Resource::AnimationManager;
		using Resource::Animation;
		using Resource::Image;
		using Resource::ImageManager;
		using Resource::RGBAInfo;

		if ( !fs::exists(path) )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}
				Resource::AseLoadOptions aseOptions;
		aseOptions.hasTransparentKey = options.hasTransparentKey;
		aseOptions.transparentKey = options.transparentKey;
		AseDocument document = AseLoader::load(path, aseOptions);

		SpriteLoadResult result;
		result.scaleMode = Rendering::ScaleMode::Fixed;
		std::vector<size_t> createdAnimationIds;
		std::vector<size_t> localImageIds;

		auto createAnimationForRange = [&](const std::string& name, __int16 fromFrame, __int16 toFrame) -> void
		{
			if ( 0 > fromFrame || toFrame < fromFrame ||
				static_cast<size_t>(toFrame) >= document.frames.size() )
			{
				throw std::runtime_error("Ase tag range is invalid.");
			}
			std::vector<size_t> clip;
			__int32 totalDuration = 0;
			for ( __int32 frameIndex = fromFrame; frameIndex <= toFrame; ++frameIndex )
			{
				size_t framePosition = static_cast<size_t>(frameIndex);
				size_t imageId = ImageManager::alloc();
				Image& image = *ImageManager::get(imageId);
				POINT imageSize = { document.width, document.height };
				image.info().setSize(imageSize);
				image.info().setBitCnt(document.width * document.height * 4);
				image.info().setColorDepth(32);
				image.info().setRGBA(true);
				image.setImage(&image.info(),
					std::vector<RGBAInfo>(document.frames[framePosition].pixels.begin(), document.frames[framePosition].pixels.end()));
				image.setLoadState(true);
				localImageIds.push_back(imageId);
				clip.push_back(imageId);
				__int32 frameDuration = document.frames[framePosition].durationMs;
				totalDuration += (0 < frameDuration ? frameDuration : 100);
			}
			__int32 frameCount = static_cast<__int32>(toFrame - fromFrame + 1);
			__int32 averageDuration = 0 < frameCount ? totalDuration / frameCount : 100;
			if ( 0 >= averageDuration )
			{
				averageDuration = 100;
			}
			size_t animationId = AnimationManager::alloc();
			try
			{
				Animation& animation = *AnimationManager::get(animationId);
				animation.setClip(std::move(clip));
				animation.setFrameDuration(std::chrono::milliseconds(averageDuration));
				createdAnimationIds.push_back(animationId);
				result.animations[name] = animationId;
				localImageIds.clear();
			}
			catch ( ... )
			{
				AnimationManager::release(animationId);
				for ( size_t imageIndex = 0; imageIndex < localImageIds.size(); ++imageIndex )
				{
					ImageManager::release(localImageIds[imageIndex]);
				}
				throw;
			}
			return;
		};

		try
		{
			if ( document.tags.empty() )
			{
				createAnimationForRange("animation", 0, static_cast<__int16>(document.frames.size() - 1));
			}
			else
			{
				for ( size_t tagIndex = 0; tagIndex < document.tags.size(); ++tagIndex )
				{
					createAnimationForRange(document.tags[tagIndex].name, document.tags[tagIndex].fromFrame, document.tags[tagIndex].toFrame);
				}
			}
			if ( result.animations.empty() )
			{
				throw std::runtime_error("Ase file contains no animation clips.");
			}
			result.defaultClip = result.animations.begin()->first;
		}
		catch ( ... )
		{
			for ( size_t animationIndex = 0; animationIndex < createdAnimationIds.size(); ++animationIndex )
			{
				AnimationManager::release(createdAnimationIds[animationIndex]);
			}
			for ( size_t imageIndex = 0; imageIndex < localImageIds.size(); ++imageIndex )
			{
				ImageManager::release(localImageIds[imageIndex]);
			}
			throw;
		}
		return result;
	}

	std::vector<std::string> AseSpriteLoader::getSupportedExtensions() const
	{
		std::vector<std::string> extensions;
		extensions.push_back(".ase");
		extensions.push_back(".aseprite");
		return extensions;
	}
}