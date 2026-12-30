#include "AseSpriteLoader.h"

#include "../Resource/AseLoader.h"
#include "../Resource/Animation.h"
#include "../Resource/Image.h"
#include "../Resource/ImageDecode.h"
#include "../Resource/RGBInfo.h"

#include <chrono>
#include <cwctype>
#include <stdexcept>
#include <utility>

namespace Isatronia::Sprite
{
	Memory::Handle<Sprite> AseSpriteFactory::load(const std::filesystem::path& path, const LoadOptions& options) const
	{
		return Detail::PublishSprite(memory(), Detail::LoadAse(memory(), path, options));
	}

	SpriteLoadResult Detail::LoadAse(Memory::IFMemory& manager, const std::filesystem::path& path, const LoadOptions& options)
	{
		namespace fs = std::filesystem;
		using Resource::AseLoader;
		using Resource::AseDocument;
		auto extension = path.extension().wstring();
		for (auto& c : extension)
			c = std::towlower(c);
		if (extension != L".ase" && extension != L".aseprite")
			throw std::runtime_error("Expected Aseprite file.");
		Resource::AseLoadOptions aseOptions;
		aseOptions.hasTransparentKey = options.hasTransparentKey;
		aseOptions.transparentKey = options.transparentKey;
		AseDocument document = AseLoader::load(path, aseOptions);

		SpriteLoadResult result;
		result.scaleMode = Rendering::ScaleMode::Fixed;
		auto createAnimationForRange = [&](const std::string& name, int fromFrame, int toFrame) -> void
		{
			if ( 0 > fromFrame || toFrame < fromFrame ||
				static_cast<size_t>(toFrame) >= document.frames.size() )
			{
				throw std::runtime_error("Ase tag range is invalid.");
			}
			Animation::Clip clip;
			int64_t totalDuration = 0;
			for ( __int32 frameIndex = fromFrame; frameIndex <= toFrame; ++frameIndex )
			{
				size_t framePosition = static_cast<size_t>(frameIndex);
				const auto& pixels = document.frames[framePosition].pixels;
				if (pixels.size() > INT_MAX / 4)
					throw std::overflow_error("Ase frame too large.");
				clip.push_back(Resource::Detail::Publish(manager, {
					static_cast<UINT>(document.width), static_cast<UINT>(document.height),
					static_cast<UINT>(pixels.size() * 4), pixels }));
				__int32 frameDuration = document.frames[framePosition].durationMs;
				totalDuration += (0 < frameDuration ? frameDuration : 100);
			}
			Animation animation;
			animation.setFrameDuration(std::chrono::milliseconds(totalDuration / (toFrame - fromFrame + 1)));
			animation.setClip(std::move(clip));
			result.animations.insert_or_assign(name, manager.create<Animation>(std::move(animation)));
		};

		if (document.frames.empty())
			throw std::runtime_error("Empty Aseprite document.");
		if (document.tags.empty())
			createAnimationForRange("animation", 0, static_cast<int>(document.frames.size()) - 1);
		else
			for (const auto& tag : document.tags)
				createAnimationForRange(tag.name, tag.fromFrame, tag.toFrame);
		result.defaultClip = result.animations.begin()->first;
		return result;
	}
}
