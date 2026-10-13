#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "RGBInfo.h"

namespace Isatronia::Resource
{
	struct AseLoadOptions
	{
	public:
		bool hasTransparentKey = false;
		RGBAInfo transparentKey = RGBAInfo(0, 0, 0, 0);
	};

	struct AseFrame
	{
		__int16 durationMs;
		std::vector<RGBAInfo> pixels;
	};

	struct AseTag
	{
		std::string name;
		__int16 fromFrame;
		__int16 toFrame;
		__int16 loopDirection;
	};

	struct AseDocument
	{
		__int32 width;
		__int32 height;
		__int16 colorDepth;
		std::vector<AseFrame> frames;
		std::vector<AseTag> tags;
	};

	class AseLoader
	{
	public:
		static AseDocument load(const std::filesystem::path& path, const AseLoadOptions& options = AseLoadOptions());
	};
}