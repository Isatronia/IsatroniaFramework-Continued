#pragma once
#include <gtest/gtest.h>
#include "ScopedTempDir.h"
#include "SyntheticImageBuilder.h"

namespace Isatronia::TestSupport
{
	struct ClipFiles
	{
		ScopedTempDir dir{ "sprite_chain" };
		std::filesystem::path red = dir.path() / "red.bmp";
		std::filesystem::path blue = dir.path() / "blue.bmp";
		std::filesystem::path first = dir.path() / "first.ifclip";
		std::filesystem::path next = dir.path() / "next.ifclip";
		std::filesystem::path config = dir.path() / "pair.ifsprite";

		void write(bool pair)
		{
			ASSERT_TRUE(WriteBmp24Fixture(red, 4, 2, std::vector<Resource::RGBAInfo>(8, Resource::RGBAInfo(255, 0, 0, 255))));
			repair();
			const auto base = "path=" + dir.path().string() + "\nframerate=10\nanim=";
			ASSERT_TRUE(WriteTextFile(first, base + (pair ? "red.bmp,red.bmp\n" : "red.bmp\n")));
			ASSERT_TRUE(WriteTextFile(next, base + (pair ? "red.bmp,blue.bmp\n" : "blue.bmp\n")));
			ASSERT_TRUE(WriteTextFile(config, "clip red=" + first.string() + "\nclip blue=" + next.string() + "\n"));
		}

		void repair()
		{
			ASSERT_TRUE(WriteBmp24Fixture(blue, 4, 2, std::vector<Resource::RGBAInfo>(8, Resource::RGBAInfo(0, 0, 255, 255))));
		}
	};
}
