//--------------------------------------------------------------------------------------
// File: AseLoaderTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "Isatronia/Resource/AseLoader.h"
#include "Isatronia/Sprite/AseSpriteLoader.h"
#include "Isatronia/Sprite/IfspriteSpriteLoader.h"
#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/ScopedTempDir.h"
#include "Support/SyntheticAseBuilder.h"

namespace
{
	using Isatronia::Resource::AseDocument;
	using Isatronia::Resource::AseLoadOptions;
	using Isatronia::Resource::AseLoader;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::ScopedResourceManagers;
	using Isatronia::TestSupport::ScopedTempDir;
	using Isatronia::TestSupport::WriteMinimalAseFile;
	using Isatronia::TestSupport::WriteSyntheticCharaAseFile;

	AseLoadOptions MakeGreenKeyOptions()
	{
		AseLoadOptions options;
		options.hasTransparentKey = true;
		options.transparentKey = RGBAInfo(0, 255, 0, 255);
		return options;
	}

	struct DurationCase
	{
		unsigned __int16 inputMs;
		__int64 expectedMs;
		const char* label;
	};

	class AseSpriteDurations : public testing::TestWithParam<DurationCase>
	{
	};
} // namespace

TEST(AseLoader, SyntheticCharacterDimensionsTagsAndGreenKey)
{
	ScopedTempDir tempDir("ase_chara");
	const std::filesystem::path assetPath = tempDir.path() / "chara.ase";
	ASSERT_TRUE(WriteSyntheticCharaAseFile(assetPath));

	AseDocument document = AseLoader::load(assetPath, MakeGreenKeyOptions());
	ASSERT_EQ(11U, document.frames.size());
	EXPECT_EQ(88, document.width);
	EXPECT_EQ(110, document.height);
	EXPECT_EQ(32, document.colorDepth);
	ASSERT_EQ(3U, document.tags.size());

	const size_t expectedPixelCount = static_cast<size_t>(document.width) * document.height;
	for (size_t frameIndex = 0; frameIndex < document.frames.size(); ++frameIndex)
	{
		EXPECT_EQ(100, document.frames[frameIndex].durationMs);
		ASSERT_EQ(expectedPixelCount, document.frames[frameIndex].pixels.size());

		size_t visiblePixelCount = 0;
		for (size_t pixelIndex = 0; pixelIndex < document.frames[frameIndex].pixels.size(); ++pixelIndex)
		{
			const RGBAInfo& pixel = document.frames[frameIndex].pixels[pixelIndex];
			if (0 != pixel.a)
			{
				++visiblePixelCount;
			}
			if (0 == pixel.r && 255 == pixel.g && 0 == pixel.b)
			{
				EXPECT_EQ(0, pixel.a);
			}
		}
		EXPECT_GT(visiblePixelCount, 0U);
	}

	AseDocument rawDocument = AseLoader::load(assetPath);
	bool greenRemains = false;
	for (size_t pixelIndex = 0; pixelIndex < rawDocument.frames[0].pixels.size(); ++pixelIndex)
	{
		const RGBAInfo& pixel = rawDocument.frames[0].pixels[pixelIndex];
		if (0 == pixel.r && 255 == pixel.g && 0 == pixel.b && 255 == pixel.a)
		{
			greenRemains = true;
			break;
		}
	}
	EXPECT_TRUE(greenRemains);

	EXPECT_EQ("idle", document.tags[0].name);
	EXPECT_EQ("lRun", document.tags[1].name);
	EXPECT_EQ("rRun", document.tags[2].name);
	EXPECT_EQ(0, document.tags[0].fromFrame);
	EXPECT_EQ(0, document.tags[0].toFrame);
	EXPECT_EQ(2, document.tags[1].fromFrame);
	EXPECT_EQ(5, document.tags[1].toFrame);
	EXPECT_EQ(8, document.tags[2].fromFrame);
	EXPECT_EQ(10, document.tags[2].toFrame);
}

TEST(AseLoader, RejectsMalformedMagicAndTruncatedFile)
{
	ScopedTempDir tempDir("ase_malformed");

	const std::filesystem::path badMagicPath = tempDir.path() / "bad_magic.ase";
	{
		std::ofstream output(badMagicPath, std::ios::binary);
		std::vector<unsigned char> data(128, 0);
		data[0] = 128;
		data[4] = 0x42;
		data[5] = 0x41;
		output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
	}
	EXPECT_THROW(AseLoader::load(badMagicPath), std::exception);

	const std::filesystem::path validPath = tempDir.path() / "valid.ase";
	ASSERT_TRUE(WriteMinimalAseFile(validPath, 100U));
	const std::filesystem::path truncatedPath = tempDir.path() / "truncated.ase";
	{
		std::ifstream input(validPath, std::ios::binary);
		std::vector<unsigned char> data(64);
		input.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
		std::ofstream output(truncatedPath, std::ios::binary);
		output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
	}
	EXPECT_THROW(AseLoader::load(truncatedPath), std::exception);
}

namespace
{
	template<bool Keyed>
	class CustomAse : private Isatronia::Memory::IFFactoryBase
	{
	public:
		struct Desc { using Factory = CustomAse; };

		CustomAse(Isatronia::Memory::IFMemory& manager, const Desc&) : IFFactoryBase(manager) {}

		auto load(const std::filesystem::path& path) const
		{
			namespace Assembly = Isatronia::Sprite::Detail;
			return Assembly::PublishSprite(memory(),
				Assembly::LoadAse(memory(), path, { Keyed, RGBAInfo(0, 255, 0, 255) }));
		}
	};
}

TEST(SpriteFactories, IndependentFormatSelection)
{
	ScopedResourceManagers managers;
	ScopedTempDir temp("explicit_ase");
	const auto path = temp.path() / "sprite.aseprite";
	ASSERT_TRUE(WriteMinimalAseFile(path, 100));
	const auto custom = temp.path() / "custom.ase";
	ASSERT_TRUE(WriteSyntheticCharaAseFile(custom));
	auto raw = managers.root.create(CustomAse<false>::Desc{}).load(custom);
	auto keyed = managers.root.create(CustomAse<true>::Desc{}).load(custom);
	EXPECT_EQ(255, raw->getRenderingTarget()->getImage()[0].a);
	EXPECT_EQ(0, keyed->getRenderingTarget()->getImage()[0].a);
	auto first = managers.root.create(Isatronia::Sprite::AseSpriteDesc{});
	auto second = managers.root.create(Isatronia::Sprite::AseSpriteDesc{});
	auto a = first.load(path);
	auto b = second.load(path);
	EXPECT_NE(a.id(), b.id());
	const auto unknown = temp.path() / "valid.unknown";
	ASSERT_TRUE(std::filesystem::copy_file(path, unknown));
	EXPECT_THROW(first.load(unknown), std::runtime_error);
	EXPECT_THROW(managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{}).load(path), std::runtime_error);
}

TEST_P(AseSpriteDurations, PreservesOrDefaultsDuration)
{
	ScopedResourceManagers managers;
	ScopedTempDir tempDir("ase_dur");
	const DurationCase tc = GetParam();

	const std::filesystem::path asePath = tempDir.path() / ("dur_" + std::to_string(tc.inputMs) + ".ase");
	ASSERT_TRUE(WriteMinimalAseFile(asePath, tc.inputMs));

	auto sprite = managers.root.create(Isatronia::Sprite::AseSpriteDesc{}).load(asePath);
	auto animation = sprite->getAnimation("animation");
	ASSERT_TRUE(animation);

	const __int64 actualMs = std::chrono::duration_cast<std::chrono::milliseconds>(animation->getFrameDuration()).count();
	std::cout << "ASE_DURATION input_ms=" << tc.inputMs << " actual_ms=" << actualMs << std::endl;
	EXPECT_EQ(std::chrono::milliseconds(tc.expectedMs), animation->getFrameDuration());
}

INSTANTIATE_TEST_SUITE_P(
	,
	AseSpriteDurations,
	testing::Values(
		DurationCase{ 150U, 150, "Duration150ms" },
		DurationCase{ 300U, 300, "Duration300ms" },
		DurationCase{ 1500U, 1500, "Duration1500ms" },
		DurationCase{ 0U, 100, "DurationZeroDefaults100ms" }),
	[](const testing::TestParamInfo<DurationCase>& info)
	{
		return std::string(info.param.label);
	});
