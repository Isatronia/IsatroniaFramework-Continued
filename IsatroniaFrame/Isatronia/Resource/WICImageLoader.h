//--------------------------------------------------------------------------------------
// File: WICImageLoader.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "LegacyImageLoader.h"

#include <filesystem>

namespace Isatronia::Resource
{
	class WICImageLoader : public ImageLoader
	{
	public:
		virtual std::pair<size_t, Image&> load(std::filesystem::path path) override;
	};
}
