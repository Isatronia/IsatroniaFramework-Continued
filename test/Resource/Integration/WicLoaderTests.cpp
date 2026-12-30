//--------------------------------------------------------------------------------------
// File: WicLoaderTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <array>
#include <initializer_list>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "Isatronia/Resource/Animation.h"
#include "Isatronia/Resource/Image.h"
#include "Isatronia/Resource/WICImageLoader.h"
#include "Isatronia/Resource/WICImageFactory.h"
#include "Support/MemoryAccess.h"
#include "Isatronia/Sprite/IfspriteSpriteLoader.h"
#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/ScopedTempDir.h"
#include "Support/SyntheticImageBuilder.h"

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::AnimationManager;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageManager;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::Resource::WICImageLoader;
	using Isatronia::Sprite::IfspriteSpriteLoader;
	using Isatronia::Sprite::SpriteLoadResult;
	using Isatronia::TestSupport::HasLeakedResourceSlots;
	using Isatronia::TestSupport::PixelEquals;
	using Isatronia::TestSupport::ReadBytesFromFile;
	using Isatronia::TestSupport::ResetResourceManagers;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::ScopedTempDir;
	using Isatronia::TestSupport::WriteBmp24Fixture;
	using Isatronia::TestSupport::WriteBytesToFile;
	using Isatronia::TestSupport::WriteJpegFixture;
	using Isatronia::TestSupport::WritePngFixture;
	using Isatronia::TestSupport::WriteTextFile;

	struct WicFixtures
	{
		std::filesystem::path tempDir;
		std::filesystem::path pngPath;
		std::filesystem::path pngUpperPath;
		std::filesystem::path jpgPath;
		std::filesystem::path jpegPath;
		std::filesystem::path jpgUpperPath;
		std::filesystem::path bmpPath;
		std::filesystem::path missingPngPath;
		std::filesystem::path truncatedPngPath;
		std::filesystem::path truncatedJpgPath;
		std::filesystem::path emptyPngPath;
		std::filesystem::path garbageJpgPath;
		std::filesystem::path bmpAsPngPath;
		std::filesystem::path pngAsJpgPath;
		std::filesystem::path unsupportedTxtPath;
		std::vector<RGBAInfo> pngPixels;
		std::vector<RGBAInfo> bmpPixels;
	};

	std::vector<RGBAInfo> BuildPngPixels()
	{
		return {
			RGBAInfo(255, 0, 0, 255), RGBAInfo(0, 255, 0, 255), RGBAInfo(0, 0, 255, 255), RGBAInfo(0, 0, 0, 0),
			RGBAInfo(200, 100, 50, 128), RGBAInfo(64, 192, 255, 64), RGBAInfo(255, 0, 255, 255), RGBAInfo(255, 255, 255, 255),
			RGBAInfo(12, 34, 56, 255), RGBAInfo(98, 76, 54, 255), RGBAInfo(255, 0, 255, 128), RGBAInfo(10, 20, 30, 255),
			RGBAInfo(255, 128, 0, 255), RGBAInfo(0, 128, 255, 255), RGBAInfo(128, 0, 255, 255), RGBAInfo(0, 0, 0, 255)
		};
	}

	std::vector<RGBAInfo> BuildBmpPixels()
	{
		return {
			RGBAInfo(255, 0, 0, 255), RGBAInfo(0, 255, 0, 255), RGBAInfo(0, 0, 255, 255), RGBAInfo(255, 0, 255, 255),
			RGBAInfo(255, 255, 0, 255), RGBAInfo(0, 255, 255, 255), RGBAInfo(120, 60, 30, 255), RGBAInfo(15, 240, 90, 255),
			RGBAInfo(255, 0, 255, 255), RGBAInfo(10, 20, 30, 255), RGBAInfo(40, 50, 60, 255), RGBAInfo(70, 80, 90, 255),
			RGBAInfo(200, 150, 100, 255), RGBAInfo(50, 100, 150, 255), RGBAInfo(255, 255, 255, 255), RGBAInfo(0, 0, 0, 255)
		};
	}

	void BuildFixtures(const std::filesystem::path& tempDir, WicFixtures& fixtures)
	{
		fixtures.tempDir = tempDir;
		fixtures.pngPath = tempDir / "frame.png";
		fixtures.pngUpperPath = tempDir / "frame_upper.PNG";
		fixtures.jpgPath = tempDir / "frame.jpg";
		fixtures.jpegPath = tempDir / "frame.jpeg";
		fixtures.jpgUpperPath = tempDir / "frame_upper.JPG";
		fixtures.bmpPath = tempDir / "frame.bmp";
		fixtures.missingPngPath = tempDir / "does_not_exist.png";
		fixtures.truncatedPngPath = tempDir / "trunc.png";
		fixtures.truncatedJpgPath = tempDir / "trunc.jpg";
		fixtures.emptyPngPath = tempDir / "empty.png";
		fixtures.garbageJpgPath = tempDir / "garbage.jpg";
		fixtures.bmpAsPngPath = tempDir / "bmp_spoof.png";
		fixtures.pngAsJpgPath = tempDir / "png_spoof.jpg";
		fixtures.unsupportedTxtPath = tempDir / "invalid.txt";

		ASSERT_LT(fixtures.bmpPath.string().size(), 128U);

		fixtures.pngPixels = BuildPngPixels();
		fixtures.bmpPixels = BuildBmpPixels();

		WritePngFixture(fixtures.pngPath, 4U, 4U, fixtures.pngPixels);
		std::filesystem::copy_file(fixtures.pngPath, fixtures.pngUpperPath, std::filesystem::copy_options::overwrite_existing);

		WriteJpegFixture(fixtures.jpgPath, 16U, 16U);
		std::filesystem::copy_file(fixtures.jpgPath, fixtures.jpegPath, std::filesystem::copy_options::overwrite_existing);
		std::filesystem::copy_file(fixtures.jpgPath, fixtures.jpgUpperPath, std::filesystem::copy_options::overwrite_existing);

		ASSERT_TRUE(WriteBmp24Fixture(fixtures.bmpPath, 4, 4, fixtures.bmpPixels));

		const std::vector<unsigned __int8> pngBytes = ReadBytesFromFile(fixtures.pngPath);
		const std::vector<unsigned __int8> jpgBytes = ReadBytesFromFile(fixtures.jpgPath);
		const std::vector<unsigned __int8> bmpBytes = ReadBytesFromFile(fixtures.bmpPath);

		const size_t pngTruncSize = (pngBytes.size() > 32U) ? 32U : (pngBytes.size() / 2U);
		const size_t jpgTruncSize = (jpgBytes.size() > 40U) ? 40U : (jpgBytes.size() / 2U);
		ASSERT_TRUE(WriteBytesToFile(fixtures.truncatedPngPath, std::vector<unsigned __int8>(pngBytes.begin(), pngBytes.begin() + static_cast<std::ptrdiff_t>(pngTruncSize))));
		ASSERT_TRUE(WriteBytesToFile(fixtures.truncatedJpgPath, std::vector<unsigned __int8>(jpgBytes.begin(), jpgBytes.begin() + static_cast<std::ptrdiff_t>(jpgTruncSize))));
		ASSERT_TRUE(WriteBytesToFile(fixtures.emptyPngPath, std::vector<unsigned __int8>()));

		const std::vector<unsigned __int8> garbageBytes = { 0xDE, 0xAD, 0xBE, 0xEF, 0x13, 0x37, 0x42, 0x99, 0x00, 0xFF, 0x55, 0xAA, 0x11, 0x22, 0x33, 0x44 };
		ASSERT_TRUE(WriteBytesToFile(fixtures.garbageJpgPath, garbageBytes));
		ASSERT_TRUE(WriteBytesToFile(fixtures.bmpAsPngPath, bmpBytes));
		ASSERT_TRUE(WriteBytesToFile(fixtures.pngAsJpgPath, pngBytes));
		ASSERT_TRUE(WriteTextFile(fixtures.unsupportedTxtPath, "not an image"));
	}

	void ExpectExactPngImage(Image& image, const std::vector<RGBAInfo>& expectedPixels)
	{
		EXPECT_TRUE(image.isLoaded());
		EXPECT_EQ(4, image.getImageInfo().getWidth());
		EXPECT_EQ(4, image.getImageInfo().getHeight());
		EXPECT_EQ(32, image.getImageInfo().getColorDepth());
		EXPECT_TRUE(image.getImageInfo().isRGBA());
		ASSERT_EQ(expectedPixels.size(), image.getImage().size());

		for (size_t i = 0; i < expectedPixels.size(); ++i)
		{
			const RGBAInfo& expected = expectedPixels[i];
			const RGBAInfo& actual = image.getImage()[i];
			EXPECT_TRUE(PixelEquals(actual, expected.r, expected.g, expected.b, expected.a));
		}
	}

	void ExpectJpegImage(Image& image, const char* label)
	{
		EXPECT_TRUE(image.isLoaded());
		EXPECT_EQ(16, image.getImageInfo().getWidth());
		EXPECT_EQ(16, image.getImageInfo().getHeight());
		EXPECT_EQ(32, image.getImageInfo().getColorDepth());
		EXPECT_TRUE(image.getImageInfo().isRGBA());
		ASSERT_EQ(256U, image.getImage().size());

		__int32 maxInteriorDiff = 0;
		for (__int32 y = 0; y < 16; ++y)
		{
			for (__int32 x = 0; x < 16; ++x)
			{
				const RGBAInfo& px = image.getImage()[static_cast<size_t>(y) * 16U + static_cast<size_t>(x)];
				EXPECT_EQ(255, px.a);

				const bool inLeftInterior = (1 <= x && x <= 6);
				const bool inRightInterior = (9 <= x && x <= 14);
				const bool inTopInterior = (1 <= y && y <= 6);
				const bool inBottomInterior = (9 <= y && y <= 14);
				if ((inLeftInterior || inRightInterior) && (inTopInterior || inBottomInterior))
				{
					__int32 expR = 0;
					__int32 expG = 0;
					__int32 expB = 0;
					if (inTopInterior && inLeftInterior)
					{
						expR = 255;
					}
					else if (inTopInterior && inRightInterior)
					{
						expG = 255;
					}
					else if (inBottomInterior && inLeftInterior)
					{
						expB = 255;
					}
					else
					{
						expR = 255;
						expG = 255;
					}
					const __int32 diffR = std::abs(static_cast<__int32>(px.r) - expR);
					const __int32 diffG = std::abs(static_cast<__int32>(px.g) - expG);
					const __int32 diffB = std::abs(static_cast<__int32>(px.b) - expB);
					if (diffR > maxInteriorDiff) { maxInteriorDiff = diffR; }
					if (diffG > maxInteriorDiff) { maxInteriorDiff = diffG; }
					if (diffB > maxInteriorDiff) { maxInteriorDiff = diffB; }
					EXPECT_LE(diffR, 16);
					EXPECT_LE(diffG, 16);
					EXPECT_LE(diffB, 16);
				}
			}
		}
		std::cout << "INFO: " << label << " max interior RGB diff = " << maxInteriorDiff << std::endl;
	}

	class WicLoaderTest : public testing::Test
	{
	protected:
		void SetUp() override
		{
			_mTempDir = std::make_unique<ScopedTempDir>("wic");
			BuildFixtures(_mTempDir->path(), _mFixtures);
			ResetResourceManagers();
			ImageManager::initialize();
			AnimationManager::initialize();
		}

		void TearDown() override
		{
			AnimationManager::finalize();
			ImageManager::finalize();
			_mTempDir.reset();
		}

		std::unique_ptr<ScopedTempDir> _mTempDir;
		WicFixtures _mFixtures;
	};
} // namespace

TEST_F(WicLoaderTest, LoadPngExact)
{
	WICImageLoader loader;
	const std::filesystem::path paths[2] = { _mFixtures.pngPath, _mFixtures.pngUpperPath };
	for (size_t i = 0; i < 2U; ++i)
	{
		std::pair<size_t, Image&> loaded = loader.load(paths[i]);
		const size_t id = loaded.first;
		ScopeExit releaseGuard([id]() { ImageManager::release(id); });
		ExpectExactPngImage(loaded.second, _mFixtures.pngPixels);
	}
	EXPECT_FALSE(HasLeakedResourceSlots(8U));
}

TEST_F(WicLoaderTest, LoadJpegOpaqueAndTolerance)
{
	WICImageLoader loader;
	const std::pair<std::filesystem::path, const char*> cases[3] = {
		{ _mFixtures.jpgPath, ".jpg" },
		{ _mFixtures.jpegPath, ".jpeg" },
		{ _mFixtures.jpgUpperPath, ".JPG" }
	};
	for (size_t i = 0; i < 3U; ++i)
	{
		std::pair<size_t, Image&> loaded = loader.load(cases[i].first);
		const size_t id = loaded.first;
		ScopeExit releaseGuard([id]() { ImageManager::release(id); });
		ExpectJpegImage(loaded.second, cases[i].second);
	}
	EXPECT_FALSE(HasLeakedResourceSlots(8U));
}

namespace
{
	namespace Memory = Isatronia::Memory;
	using Memory::Detail::Access;
	using Memory::Detail::CreationEvent;
	using Memory::Detail::CreationTrace;
	using Memory::Detail::g_creationTrace;
	using Isatronia::Resource::WICImageDesc;

	std::array<std::pair<std::filesystem::path, const char*>, 8> BadInputs(const WicFixtures& _F)
	{
		return {{
			{ _F.missingPngPath, "missing .png" },
			{ _F.truncatedPngPath, "truncated .png" },
			{ _F.truncatedJpgPath, "truncated .jpg" },
			{ _F.emptyPngPath, "empty 0-byte .png" },
			{ _F.garbageJpgPath, "garbage .jpg" },
			{ _F.bmpAsPngPath, "BMP spoofed as .png" },
			{ _F.pngAsJpgPath, "PNG spoofed as .jpg" },
			{ _F.unsupportedTxtPath, "unsupported .txt" }
		}};
	}

	void ExpectEvents(const CreationTrace& _TRACE, std::initializer_list<CreationEvent> _EXPECTED)
	{
		ASSERT_EQ(_EXPECTED.size(), _TRACE.count);
		size_t i = 0;
		for (CreationEvent _EVENT : _EXPECTED)
			EXPECT_EQ(_EVENT, _TRACE.events[i++]);
	}
}

TEST_F(WicLoaderTest, ManagedDecodeBeforeReserve)
{
	Memory::IFMemory memory;
	Memory::IFRootFactory root(memory);
	const Isatronia::Resource::WICImageFactory factory = root.create(WICImageDesc{});
	CreationTrace trace{ &memory, typeid(Image) };
	CreationTrace* previous = g_creationTrace;
	ScopeExit restore([previous]() { g_creationTrace = previous; });
	g_creationTrace = &trace;

	Memory::Handle<Image> image = factory.load(_mFixtures.pngUpperPath);
	ExpectEvents(trace, { CreationEvent::Decoded, CreationEvent::Reserved, CreationEvent::Published });
	ASSERT_TRUE(Access::belongs(image, memory));
	ExpectExactPngImage(*image, _mFixtures.pngPixels);
	EXPECT_EQ(1U, Access::read(memory).slot.owners);
	image.reset();
	const auto baseline = Access::read(memory);
	ASSERT_EQ(Memory::Detail::Phase::Free, baseline.slot.phase);
	ASSERT_EQ(0U, baseline.slot.owners);

	for (const auto& [_PATH, _LABEL] : BadInputs(_mFixtures))
	{
		SCOPED_TRACE(_LABEL);
		trace.count = 0;
		EXPECT_THROW((void)factory.load(_PATH), std::runtime_error);
		ExpectEvents(trace, {});
		const auto after = Access::read(memory);
		EXPECT_EQ(baseline.slot.generation, after.slot.generation);
		EXPECT_EQ(baseline.slot.phase, after.slot.phase);
		EXPECT_EQ(0U, after.slot.owners);
		EXPECT_EQ(0U, after.pending);
	}

	trace.count = 0;
	trace.failConstruction = true;
	EXPECT_THROW((void)factory.load(_mFixtures.jpgPath), std::bad_alloc);
	ExpectEvents(trace, { CreationEvent::Decoded, CreationEvent::Reserved, CreationEvent::RolledBack });
	const auto rollback = Access::read(memory);
	EXPECT_EQ(baseline.slot.generation, rollback.slot.generation);
	EXPECT_EQ(Memory::Detail::Phase::Free, rollback.slot.phase);
	EXPECT_EQ(0U, rollback.slot.owners);
	EXPECT_EQ(0U, rollback.pending);

	trace.count = 0;
	trace.failConstruction = false;
	image = factory.load(_mFixtures.jpgPath);
	ExpectEvents(trace, { CreationEvent::Decoded, CreationEvent::Reserved, CreationEvent::Published });
	EXPECT_EQ(Memory::Detail::Encode(0, baseline.slot.generation), image.id());
	ExpectJpegImage(*image, "managed retry");
	image.reset();
	EXPECT_EQ(baseline.slot.generation + 1U, Access::read(memory).slot.generation);
}

TEST_F(WicLoaderTest, FailureNoLeak)
{
	const size_t sentinelBefore = ImageManager::alloc();
	ImageManager::release(sentinelBefore);

	const auto badCases = BadInputs(_mFixtures);

	WICImageLoader loader;
	for (size_t i = 0; i < 8U; ++i)
	{
		SCOPED_TRACE(badCases[i].second);
		bool threw = false;
		try
		{
			std::pair<size_t, Image&> unexpected = loader.load(badCases[i].first);
			ImageManager::release(unexpected.first);
		}
		catch (const std::exception&)
		{
			threw = true;
		}
		EXPECT_TRUE(threw);
		EXPECT_FALSE(HasLeakedResourceSlots(16U));
	}

	const size_t sentinelAfter = ImageManager::alloc();
	ImageManager::release(sentinelAfter);
	EXPECT_EQ(sentinelBefore, sentinelAfter);
}

TEST_F(WicLoaderTest, UnicodePath)
{
	const std::filesystem::path unicodePath = _mFixtures.tempDir / std::filesystem::path(L"\u6D4B\u8BD5_\u03B1.png");
	std::filesystem::copy_file(_mFixtures.pngPath, unicodePath, std::filesystem::copy_options::overwrite_existing);
	ScopeExit removeUnicode([unicodePath]()
	{
		std::error_code ec;
		std::filesystem::remove(unicodePath, ec);
	});

	{
		WICImageLoader loader;
		std::pair<size_t, Image&> loaded = loader.load(unicodePath);
		const size_t id = loaded.first;
		ScopeExit releaseGuard([id]() { ImageManager::release(id); });
		ExpectExactPngImage(loaded.second, _mFixtures.pngPixels);
	}
	EXPECT_FALSE(HasLeakedResourceSlots(8U));
}

TEST_F(WicLoaderTest, RepeatedLoadReleaseLifecycle)
{
	const std::filesystem::path clipPath = _mFixtures.tempDir / "lifecycle.ifclip";
	const std::filesystem::path spritePath = _mFixtures.tempDir / "lifecycle.ifsprite";
	ASSERT_TRUE(WriteTextFile(clipPath, "path = " + _mFixtures.tempDir.string() + "\nframerate = 12\nanim = frame.bmp, frame.jpg, frame_upper.PNG\n"));
	ASSERT_TRUE(WriteTextFile(spritePath, "mode = repeat\nclip idle = " + clipPath.string() + "\n"));

	WICImageLoader wicLoader;
	IfspriteSpriteLoader spriteLoader;

	size_t maxImgIdWarmup = 0U;
	size_t maxAnimIdWarmup = 0U;

	for (__int32 iter = 0; iter < 50; ++iter)
	{
		std::pair<size_t, Image&> pngLoaded = wicLoader.load(_mFixtures.pngPath);
		const size_t pngId = pngLoaded.first;
		ScopeExit releasePng([pngId]() { ImageManager::release(pngId); });

		std::pair<size_t, Image&> jpgLoaded = wicLoader.load(_mFixtures.jpgPath);
		const size_t jpgId = jpgLoaded.first;
		ScopeExit releaseJpg([jpgId]() { ImageManager::release(jpgId); });

		SpriteLoadResult sprite = spriteLoader.load(spritePath);
		ScopeExit releaseSprite([&sprite]()
		{
			for (const auto& [name, animId] : sprite.animations)
			{
				(void)name;
				AnimationManager::release(animId);
			}
		});

		ExpectExactPngImage(pngLoaded.second, _mFixtures.pngPixels);
		EXPECT_EQ(255, jpgLoaded.second.getImage()[0].a);

		const size_t animId = sprite.animations["idle"];
		ObserverPtr<Animation> animPtr = AnimationManager::get(animId);
		ASSERT_NE(nullptr, animPtr.get());
		ASSERT_EQ(3U, animPtr->getClip().size());
		ExpectExactPngImage(*animPtr->getImageByIndex(2U), _mFixtures.pngPixels);

		size_t iterMaxImgId = (pngId > jpgId) ? pngId : jpgId;
		for (size_t imgId : animPtr->getClip())
		{
			if (imgId > iterMaxImgId)
			{
				iterMaxImgId = imgId;
			}
		}

		if (0 == iter)
		{
			maxImgIdWarmup = iterMaxImgId;
			maxAnimIdWarmup = animId;
		}
		else
		{
			EXPECT_LE(iterMaxImgId, maxImgIdWarmup);
			EXPECT_LE(animId, maxAnimIdWarmup);
		}
	}

	EXPECT_FALSE(HasLeakedResourceSlots(32U));

	std::vector<size_t> imgProbes;
	for (size_t i = 0; i < maxImgIdWarmup; ++i)
	{
		const size_t probeId = ImageManager::alloc();
		imgProbes.push_back(probeId);
		EXPECT_LE(probeId, maxImgIdWarmup);
	}
	for (size_t probeId : imgProbes)
	{
		ImageManager::release(probeId);
	}

	std::vector<size_t> animProbes;
	for (size_t i = 0; i < maxAnimIdWarmup; ++i)
	{
		const size_t probeId = AnimationManager::alloc();
		animProbes.push_back(probeId);
		EXPECT_LE(probeId, maxAnimIdWarmup);
	}
	for (size_t probeId : animProbes)
	{
		AnimationManager::release(probeId);
	}
}
