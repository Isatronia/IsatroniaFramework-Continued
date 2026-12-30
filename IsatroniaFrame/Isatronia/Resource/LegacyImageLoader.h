#pragma once

#include "Image.h"
#include "../Framework/IFMemory.h"

namespace Isatronia::Resource
{
	using ImageManager = Isatronia::Framework::IFResourceManager<Image>;

	class ImageLoader : public Isatronia::Framework::ResourceLoader<Image>
	{
	public:
		virtual std::pair<size_t, Image&> load(std::filesystem::path path) noexcept(false) = 0;
	};
}
