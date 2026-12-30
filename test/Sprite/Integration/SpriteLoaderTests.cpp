//--------------------------------------------------------------------------------------
// File: SpriteLoaderTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <cmath>
#include <set>
#include <future>
#include <barrier>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Isatronia/Rendering/RenderTypes.h"
#include "Isatronia/Resource/Animation.h"
#include "Isatronia/Resource/AseLoader.h"
#include "Isatronia/Resource/Image.h"
#include "Isatronia/Sprite/Sprite.h"
#include "Isatronia/Sprite/AseSpriteLoader.h"
#include "Isatronia/Sprite/IfspriteSpriteLoader.h"
#include "Support/ImageLifetime.h"
#include "Support/SpriteFiles.h"
#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/ScopedTempDir.h"
#include "Support/SyntheticAseBuilder.h"
#include "Support/SyntheticImageBuilder.h"

namespace
{
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::AseDocument;
	using Isatronia::Resource::AseLoader;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::Sprite::Sprite;
	using Isatronia::TestSupport::PixelEquals;
	using Isatronia::TestSupport::ReadBytesFromFile;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::ScopedResourceManagers;
	using Isatronia::TestSupport::ScopedTempDir;
	using Isatronia::TestSupport::WriteBmp24Fixture;
	using Isatronia::TestSupport::WriteBytesToFile;
	using Isatronia::TestSupport::WriteJpegFixture;
	using Isatronia::TestSupport::WritePngFixture;
	using Isatronia::TestSupport::WriteSinglePixelBmp32Fixture;
	using Isatronia::TestSupport::WriteSyntheticCharaAseFile;
	using Isatronia::TestSupport::WriteTextFile;

	// A caller can select another implementation for the same PNG extension.
	struct Sentinel
	{
		struct Desc { using Factory = Sentinel; };

		Sentinel(Isatronia::Memory::IFMemory&, const Desc&) {}

		void load(const std::filesystem::path& path)
		{
			EXPECT_EQ(".png", path.extension());
			called = true;
			throw std::runtime_error("sentinel");
		}

		bool called = false;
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
} // namespace

TEST(SpriteConfig, RejectsInvalidTransparentKeyMixedKeysAndNonAseSprite)
{
	ScopedTempDir tempDir("spr_cfg");
	ScopedResourceManagers managers;
	auto factory = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{});

	const std::filesystem::path assetPath = tempDir.path() / "chara.ase";
	ASSERT_TRUE(WriteSyntheticCharaAseFile(assetPath));

	const std::filesystem::path invalidKeyPath = tempDir.path() / "invalid_key.ifsprite";
	ASSERT_TRUE(WriteTextFile(
		invalidKeyPath,
		"mode=fixed\nsprite=" + assetPath.string() + "\nTransparentKeyRGB=#GGGGGGGG\n"));
	EXPECT_THROW(factory.load(invalidKeyPath), std::exception);

	const std::filesystem::path mixedPath = tempDir.path() / "mixed.ifsprite";
	ASSERT_TRUE(WriteTextFile(
		mixedPath,
		"mode=fixed\nsprite=" + assetPath.string() + "\nclip idle=" + (tempDir.path() / "missing.ifclip").string() + "\n"));
	EXPECT_THROW(factory.load(mixedPath), std::exception);

	const std::filesystem::path nonAsePath = tempDir.path() / "non_ase.ifsprite";
	ASSERT_TRUE(WriteTextFile(
		nonAsePath,
		"mode=fixed\nsprite=" + (tempDir.path() / "image.bmp").string() + "\n"));
	EXPECT_THROW(factory.load(nonAsePath), std::exception);
}

TEST(SpriteIntegration, SyntheticAseAndBmpClipSprites)
{
	ScopedResourceManagers managers;
	ScopedTempDir tempDir("spr_int");


	const std::filesystem::path assetPath = tempDir.path() / "chara.ase";
	ASSERT_TRUE(WriteSyntheticCharaAseFile(assetPath));
	const std::filesystem::path configPath = tempDir.path() / "charaSprite.ifsprite";
	ASSERT_TRUE(WriteTextFile(
		configPath,
		"mode=fixed\nsprite=" + assetPath.string() + "\nTransparentKeyRGB=#00FF00FF\n"));

	AseDocument document = AseLoader::load(assetPath);

	// Independent direct loads.
	{
		auto sprite = managers.root.create(Isatronia::Sprite::AseSpriteDesc{}).load(assetPath);
		EXPECT_EQ(ScaleMode::Fixed, sprite->getRenderingMode());

		for (size_t tagIndex = 0; tagIndex < document.tags.size(); ++tagIndex)
		{
			std::string tagName = document.tags[tagIndex].name;
			auto animation = sprite->getAnimation(tagName);
			ASSERT_TRUE(animation);
			const size_t expectedClipSize =
				static_cast<size_t>(document.tags[tagIndex].toFrame - document.tags[tagIndex].fromFrame + 1);
			EXPECT_EQ(expectedClipSize, animation->getClip().size());

			sprite->setCurrentAnimClip(tagName);
			EXPECT_TRUE(sprite->getRenderingTarget());
		}

		auto another = managers.root.create(Isatronia::Sprite::AseSpriteDesc{}).load(assetPath);
		EXPECT_EQ(ScaleMode::Fixed, another->getRenderingMode());
	}

	// Config-driven .ifsprite wrapping synthetic .ase applies TransparentKeyRGB.
	{
		auto configSprite = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{}).load(configPath);
		std::string idleName = "idle";
		auto idleAnimation = configSprite->getAnimation(idleName);
		ASSERT_TRUE(idleAnimation);
		auto idleImage = idleAnimation->getImageByIndex(0);
		ASSERT_TRUE(idleImage);

		const std::vector<RGBAInfo>& rawPixels = document.frames[0].pixels;
		const std::vector<RGBAInfo>& configPixels = idleImage->getImage();
		ASSERT_EQ(rawPixels.size(), configPixels.size());

		size_t greenPixelCount = 0;
		for (size_t pixelIndex = 0; pixelIndex < configPixels.size(); ++pixelIndex)
		{
			const RGBAInfo& rawPixel = rawPixels[pixelIndex];
			if (0 == rawPixel.r && 255 == rawPixel.g && 0 == rawPixel.b)
			{
				++greenPixelCount;
				EXPECT_EQ(0, configPixels[pixelIndex].a);
			}
		}
		EXPECT_GT(greenPixelCount, 0U);
	}

	// Config-driven BMP .ifclip applies TransparentKeyRGB and clears RGB.
	{
		const std::filesystem::path bmpPath = tempDir.path() / "key_test.bmp";
		const std::filesystem::path clipPath = tempDir.path() / "key_test.ifclip";
		const std::filesystem::path bmpConfigPath = tempDir.path() / "key_test.ifsprite";
		ASSERT_TRUE(WriteSinglePixelBmp32Fixture(bmpPath, 0, 0, 255, 255));
		ASSERT_TRUE(WriteTextFile(
			clipPath,
			"path=" + tempDir.path().string() + "\\\nframerate=1\nanim=key_test.bmp\n"));
		ASSERT_TRUE(WriteTextFile(
			bmpConfigPath,
			"mode=fixed\nclip idle=" + clipPath.string() + "\nTransparentKeyRGB=#FF0000FF\n"));

		auto bmpSprite = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{}).load(bmpConfigPath);
		std::string clipName = "idle";
		auto bmpAnimation = bmpSprite->getAnimation(clipName);
		ASSERT_TRUE(bmpAnimation);
		auto bmpImage = bmpAnimation->getImageByIndex(0);
		ASSERT_TRUE(bmpImage);
		const RGBAInfo& pixel = (*bmpImage)[0];
		EXPECT_EQ(0, pixel.a);
		EXPECT_EQ(0, pixel.r);
		EXPECT_EQ(0, pixel.g);
		EXPECT_EQ(0, pixel.b);
	}
}

TEST(SpriteMixedClip, IfclipIfspriteKeyingRevisionsAndValidation)
{
	ScopedTempDir tempDir("spr_mix");
	ScopedResourceManagers managers;
	const std::vector<RGBAInfo> pngPixels = BuildPngPixels();
	const std::vector<RGBAInfo> bmpPixels = BuildBmpPixels();

	const std::filesystem::path pngPath = tempDir.path() / "frame.png";
	const std::filesystem::path pngUpperPath = tempDir.path() / "frame_upper.PNG";
	const std::filesystem::path jpgPath = tempDir.path() / "frame.jpg";
	const std::filesystem::path jpegPath = tempDir.path() / "frame.jpeg";
	const std::filesystem::path bmpPath = tempDir.path() / "frame.bmp";
	ASSERT_LT(bmpPath.string().size(), 128U);

	WritePngFixture(pngPath, 4U, 4U, pngPixels);
	std::filesystem::copy_file(pngPath, pngUpperPath, std::filesystem::copy_options::overwrite_existing);
	WriteJpegFixture(jpgPath, 16U, 16U);
	std::filesystem::copy_file(jpgPath, jpegPath, std::filesystem::copy_options::overwrite_existing);
	ASSERT_TRUE(WriteBmp24Fixture(bmpPath, 4, 4, bmpPixels));

	const std::filesystem::path mixedClipPath = tempDir.path() / "mixed.ifclip";
	const std::filesystem::path singlePngClipPath = tempDir.path() / "single_png.ifclip";
	const std::filesystem::path spritePath = tempDir.path() / "mixed.ifsprite";
	const std::filesystem::path badKeySpritePath = tempDir.path() / "bad_key.ifsprite";
	const std::filesystem::path mixSpriteFirstPath = tempDir.path() / "mix_sprite_first.ifsprite";
	const std::filesystem::path mixClipFirstPath = tempDir.path() / "mix_clip_first.ifsprite";
	const std::filesystem::path dupClipSpritePath = tempDir.path() / "dup_clip.ifsprite";

	ASSERT_TRUE(WriteTextFile(
		mixedClipPath,
		"path = " + tempDir.path().string() + "\nframerate = 12\nanim = frame.bmp, frame.jpg, frame.jpeg, frame_upper.PNG, \n"));
	ASSERT_TRUE(WriteTextFile(
		singlePngClipPath,
		"path = " + tempDir.path().string() + "\nframerate = 10\nanim = frame.png\n"));

	auto sentinel = managers.root.create(Sentinel::Desc{});
	{
		auto loadedAnim = managers.root.create(Isatronia::Resource::AnimationDesc{}).load(mixedClipPath);
		ASSERT_EQ(4U, loadedAnim->getClip().size());
		EXPECT_LT(std::fabs(loadedAnim->getFrameRate() - 12.0f), 1.0f);

		auto f0 = loadedAnim->getImageByIndex(0U);
		auto f1 = loadedAnim->getImageByIndex(1U);
		auto f2 = loadedAnim->getImageByIndex(2U);
		auto f3 = loadedAnim->getImageByIndex(3U);
		ASSERT_TRUE(f0);
		ASSERT_TRUE(f1);
		ASSERT_TRUE(f2);
		ASSERT_TRUE(f3);

		EXPECT_FALSE(f0->getImageInfo().isRGBA());
		EXPECT_EQ(24, f0->getImageInfo().getColorDepth());
		ASSERT_EQ(bmpPixels.size(), f0->getImage().size());
		for (size_t i = 0; i < bmpPixels.size(); ++i)
		{
			EXPECT_TRUE(PixelEquals(f0->getImage()[i], bmpPixels[i].r, bmpPixels[i].g, bmpPixels[i].b, 255));
		}

		EXPECT_EQ(255, f1->getImage()[0].a);
		EXPECT_EQ(255, f2->getImage()[0].a);
		ASSERT_EQ(pngPixels.size(), f3->getImage().size());
		for (size_t i = 0; i < pngPixels.size(); ++i)
		{
			EXPECT_TRUE(PixelEquals(f3->getImage()[i], pngPixels[i].r, pngPixels[i].g, pngPixels[i].b, pngPixels[i].a));
		}

		EXPECT_LT(f0->getRevision(), f1->getRevision());
		EXPECT_LT(f1->getRevision(), f2->getRevision());
		EXPECT_LT(f2->getRevision(), f3->getRevision());
	}
	EXPECT_TRUE(managers.empty());

	EXPECT_FALSE(sentinel.called);
	EXPECT_THROW(sentinel.load(pngPath), std::runtime_error);
	EXPECT_TRUE(sentinel.called);

	// Mixed .ifsprite with whitespace around '=', Repeat mode, TransparentKeyRGB, and revision bump.
	ASSERT_TRUE(WriteTextFile(
		spritePath,
		"mode = repeat\nTransparentKeyRGB = #FF00FFFF\nclip idle = " + mixedClipPath.string() + "\n"));
	{
		auto spriteLoader = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{});
		auto result = spriteLoader.load(spritePath);
		EXPECT_EQ(1U, managers.live<Animation>());

		EXPECT_EQ(ScaleMode::Repeat, result->getRenderingMode());

		auto idleAnim = result->getAnimation("idle");
		ASSERT_TRUE(idleAnim);
		ASSERT_EQ(4U, idleAnim->getClip().size());

		auto bmpFrame = idleAnim->getImageByIndex(0U);
		auto jpgFrame = idleAnim->getImageByIndex(1U);
		auto jpegFrame = idleAnim->getImageByIndex(2U);
		auto pngFrame = idleAnim->getImageByIndex(3U);
		ASSERT_TRUE(bmpFrame);
		ASSERT_TRUE(jpgFrame);
		ASSERT_TRUE(jpegFrame);
		ASSERT_TRUE(pngFrame);

		for (size_t i = 0; i < bmpPixels.size(); ++i)
		{
			const RGBAInfo& exp = bmpPixels[i];
			const RGBAInfo& act = bmpFrame->getImage()[i];
			if (255 == exp.r && 0 == exp.g && 255 == exp.b)
			{
				EXPECT_TRUE(PixelEquals(act, 0, 0, 0, 0));
			}
			else
			{
				EXPECT_TRUE(PixelEquals(act, exp.r, exp.g, exp.b, 255));
			}
		}

		for (size_t i = 0; i < pngPixels.size(); ++i)
		{
			const RGBAInfo& exp = pngPixels[i];
			const RGBAInfo& act = pngFrame->getImage()[i];
			if (255 == exp.r && 0 == exp.g && 255 == exp.b && 255 == exp.a)
			{
				EXPECT_TRUE(PixelEquals(act, 0, 0, 0, 0));
			}
			else
			{
				EXPECT_TRUE(PixelEquals(act, exp.r, exp.g, exp.b, exp.a));
			}
		}

		EXPECT_LT(jpgFrame->getRevision(), jpegFrame->getRevision());
		EXPECT_GT(bmpFrame->getRevision(), jpegFrame->getRevision());
		EXPECT_GT(pngFrame->getRevision(), bmpFrame->getRevision());
	}
	EXPECT_TRUE(managers.empty());

	// Error paths.
	ASSERT_TRUE(WriteTextFile(
		badKeySpritePath,
		"mode = fixed\nTransparentKeyRGB = NOTHEX\nclip idle = " + mixedClipPath.string() + "\n"));
	{
		auto spriteLoader = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{});
		bool threw = false;
		std::string errorMessage;
		try
		{
			(void)spriteLoader.load(badKeySpritePath);
		}
		catch (const std::exception& ex)
		{
			threw = true;
			errorMessage = ex.what();
		}
		EXPECT_TRUE(threw);
		EXPECT_NE(std::string::npos, errorMessage.find("TransparentKeyRGB"));
		EXPECT_TRUE(managers.empty());
	}

	ASSERT_TRUE(WriteTextFile(
		mixSpriteFirstPath,
		"mode = fixed\nsprite = missing.ase\nclip idle = " + mixedClipPath.string() + "\n"));
	{
		auto spriteLoader = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{});
		bool threw = false;
		std::string errorMessage;
		try
		{
			(void)spriteLoader.load(mixSpriteFirstPath);
		}
		catch (const std::exception& ex)
		{
			threw = true;
			errorMessage = ex.what();
		}
		EXPECT_TRUE(threw);
		EXPECT_NE(std::string::npos, errorMessage.find("cannot mix sprite and clip"));
		EXPECT_TRUE(managers.empty());
	}

	ASSERT_TRUE(WriteTextFile(
		mixClipFirstPath,
		"mode = fixed\nclip idle = " + mixedClipPath.string() + "\nsprite = missing.ase\n"));
	{
		auto spriteLoader = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{});
		bool threw = false;
		std::string errorMessage;
		try
		{
			(void)spriteLoader.load(mixClipFirstPath);
		}
		catch (const std::exception& ex)
		{
			threw = true;
			errorMessage = ex.what();
		}
		EXPECT_TRUE(threw);
		EXPECT_NE(std::string::npos, errorMessage.find("cannot mix sprite and clip"));
		EXPECT_TRUE(managers.empty());
	}

	// Duplicate clip replaces the first binding.
	ASSERT_TRUE(WriteTextFile(
		dupClipSpritePath,
		"mode = fixed\nclip idle = " + mixedClipPath.string() + "\nclip idle = " + singlePngClipPath.string() + "\n"));
	{
		auto spriteLoader = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{});
		auto result = spriteLoader.load(dupClipSpritePath);
		EXPECT_EQ(1U, managers.live<Animation>());
		EXPECT_EQ(1U, managers.live<Image>());
		EXPECT_FALSE(result->getAnimation("missing"));
		auto idleAnim = result->getAnimation("idle");
		ASSERT_TRUE(idleAnim);
		EXPECT_EQ(1U, idleAnim->getClip().size());
	}
	EXPECT_TRUE(managers.empty());
}

TEST(SpriteMixedClip, RollbackRecyclesImageAndAnimationSlots)
{
	ScopedTempDir tempDir("spr_rb");
	const std::vector<RGBAInfo> pngPixels = BuildPngPixels();
	const std::filesystem::path pngPath = tempDir.path() / "frame.png";
	const std::filesystem::path jpgPath = tempDir.path() / "frame.jpg";
	const std::filesystem::path truncJpgPath = tempDir.path() / "trunc.jpg";
	const std::filesystem::path invalidTxtPath = tempDir.path() / "invalid.txt";

	WritePngFixture(pngPath, 4U, 4U, pngPixels);
	WriteJpegFixture(jpgPath, 16U, 16U);
	const std::vector<unsigned __int8> jpgBytes = ReadBytesFromFile(jpgPath);
	const size_t jpgTruncSize = (jpgBytes.size() > 40U) ? 40U : (jpgBytes.size() / 2U);
	ASSERT_TRUE(WriteBytesToFile(truncJpgPath, std::vector<unsigned __int8>(jpgBytes.begin(), jpgBytes.begin() + static_cast<std::ptrdiff_t>(jpgTruncSize))));
	ASSERT_TRUE(WriteTextFile(invalidTxtPath, "not an image"));

	const std::filesystem::path badJpgClipPath = tempDir.path() / "rollback_bad_jpg.ifclip";
	const std::filesystem::path badExtClipPath = tempDir.path() / "rollback_bad_ext.ifclip";
	const std::filesystem::path emptyClipPath = tempDir.path() / "rollback_empty.ifclip";
	const std::filesystem::path okClipPath = tempDir.path() / "rollback_ok.ifclip";
	const std::filesystem::path spriteRollbackPath = tempDir.path() / "rollback.ifsprite";

	const std::string basePathLine = "path = " + tempDir.path().string() + "\nframerate = 10\n";
	ASSERT_TRUE(WriteTextFile(badJpgClipPath, basePathLine + "anim = frame.png, trunc.jpg\n"));
	ASSERT_TRUE(WriteTextFile(badExtClipPath, basePathLine + "anim = frame.png, invalid.txt\n"));
	ASSERT_TRUE(WriteTextFile(emptyClipPath, basePathLine + "anim =\n"));
	ASSERT_TRUE(WriteTextFile(okClipPath, basePathLine + "anim = frame.png, frame.jpg\n"));
	ASSERT_TRUE(WriteTextFile(spriteRollbackPath, "mode = fixed\nclip ok = " + okClipPath.string() + "\nclip bad = " + badJpgClipPath.string() + "\n"));

	const std::pair<std::filesystem::path, const char*> clipCases[3] = {
		{ badJpgClipPath, "valid PNG + corrupt JPEG" },
		{ badExtClipPath, "valid PNG + unsupported .txt" },
		{ emptyClipPath, "empty anim =" }
	};

	for (size_t i = 0; i < 3U; ++i)
	{
		SCOPED_TRACE(clipCases[i].second);
		ScopedResourceManagers managers;
		auto clips = managers.root.create(Isatronia::Resource::AnimationDesc{});
		EXPECT_THROW(clips.load(clipCases[i].first), std::exception);
		EXPECT_TRUE(managers.empty());
		{
			auto retry = clips.load(okClipPath);
			ASSERT_EQ(2U, retry->getClip().size());
			EXPECT_NE(retry->getImageByIndex(0).id(), retry->getImageByIndex(1).id());
			EXPECT_EQ(2U, managers.live<Image>());
			EXPECT_EQ(1U, managers.live<Animation>());
		}
		EXPECT_TRUE(managers.empty());
	}

	ScopedResourceManagers managers;
	auto sprites = managers.root.create(Isatronia::Sprite::IfspriteSpriteDesc{});
	Isatronia::Memory::Detail::Access::limit(managers.memory, 6, 4095, 32);
	EXPECT_THROW(sprites.load(spriteRollbackPath), std::exception);
	EXPECT_TRUE(managers.empty());

	// Repair the second clip and hold the full original probe population at once.
	ASSERT_TRUE(WriteTextFile(badJpgClipPath, basePathLine + "anim = frame.png\n"));
	{
		auto retry = sprites.load(spriteRollbackPath);
		auto first = retry->getAnimation("ok");
		auto second = retry->getAnimation("bad");
		ASSERT_TRUE(first && second);
		EXPECT_EQ(3U, managers.live<Image>());
		EXPECT_EQ(2U, managers.live<Animation>());
		std::set<Isatronia::Memory::ObjectID> ids{ retry.id(), first.id(), second.id() };
		for (const auto& clip : { first, second })
			for (const auto& frame : clip->getClip())
				EXPECT_TRUE(ids.insert(frame.id()).second);
		EXPECT_EQ(6U, ids.size());
	}
	EXPECT_TRUE(managers.empty());
}

namespace
{
	namespace Mem = Isatronia::Memory;
	namespace Support = Isatronia::TestSupport;
	using Isatronia::Sprite::AseSpriteDesc;
	using Isatronia::Sprite::IfspriteSpriteDesc;
	using Isatronia::Resource::AnimationDesc;
	using Isatronia::Framework::TimePoint;
	using Mem::Detail::Access;
	using namespace std::chrono_literals;
}

TEST(SpriteOwnership, ApplyMoveAndIndependentPlayback)
{
	for (bool callerLast : { false, true })
	{
		ScopedResourceManagers env;
		Support::ImageLifetime trace;
		auto frame = env.memory.create<Image>();
		const auto id = frame.id();
		auto a = env.memory.create<Animation>();
		auto b = env.memory.create<Animation>();
		const TimePoint origin{};
		for (const auto& anim : { a, b })
		{
			anim->setFrameDuration(100ms);
			anim->setClip({ frame, env.memory.create<Image>(), env.memory.create<Image>() }, origin);
		}
		Sprite first, second;
		EXPECT_THROW(first.getRenderingTarget(), std::logic_error);
		first.apply({ { { "first", a } }, "first", ScaleMode::Repeat });
		second.apply({ { { "second", b } }, "second" });
		trace.check(env.memory, id, 3, 0);
		EXPECT_FALSE(first.getAnimation("missing"));
		EXPECT_FALSE(first.setCurrentAnimClip("missing"));
		EXPECT_EQ(a->getImageByIndex(1).id(), a->getCurrentImage(origin + 150ms).id());
		EXPECT_EQ(id, b->getCurrentImage(origin + 50ms).id());
		EXPECT_THROW(first.apply({}), std::invalid_argument);
		EXPECT_THROW(first.apply({ { { "x", {} } }, "x" }), std::invalid_argument);
		EXPECT_THROW(first.apply({ { { "x", b }, { "y", {} } }, "x" }), std::invalid_argument);
		EXPECT_THROW(first.apply({ { { "x", b } }, "missing" }), std::invalid_argument);
		EXPECT_EQ(a.id(), first.getAnimation("first").id());
		EXPECT_EQ(ScaleMode::Repeat, first.getRenderingMode());
		EXPECT_EQ(a->getImageByIndex(2).id(), a->getCurrentImage(origin + 200ms).id());
		trace.check(env.memory, id, 3, 0);
		a->setClip({ env.memory.create<Image>() });
		trace.check(env.memory, id, 2, 0);
		Sprite moved(std::move(first));
		EXPECT_THROW(first.getRenderingTarget(), std::logic_error);
		EXPECT_EQ(a->getImageByIndex(0).id(), moved.getRenderingTarget().id());
		first = std::move(moved);
		EXPECT_THROW(moved.getRenderingTarget(), std::logic_error);
		EXPECT_EQ(a->getImageByIndex(0).id(), first.getRenderingTarget().id());
		first.apply({ { { "empty", env.memory.create<Animation>() } }, "empty" });
		EXPECT_THROW(first.getRenderingTarget(), std::logic_error);
		EXPECT_EQ(id, b->getCurrentImage(origin + 99ms).id());
		EXPECT_EQ(b->getImageByIndex(1).id(), b->getCurrentImage(origin + 100ms).id());
		b = {};
		if (!callerLast)
		{
			frame = {};
			trace.check(env.memory, id, 1, 0);
			EXPECT_EQ(id, second.getAnimation("second")->getImageByIndex(0).id());
		}
		second.apply({ { { "new", a } }, "new" });
		if (callerLast)
		{
			trace.check(env.memory, id, 1, 0);
			EXPECT_EQ(id, frame.id());
			frame = {};
		}
		trace.check(env.memory, id, 0, 1);
	}
}

TEST(SpriteOwnership, OverlapIsIndependent)
{
	ScopedTempDir dir("overlap");
	const auto path = dir.path() / "overlap.ase";
	ASSERT_TRUE(WriteSyntheticCharaAseFile(path, { { "left", 0, 2 }, { "right", 2, 4 } }));
	ScopedResourceManagers env;
	Support::ImageLifetime trace;
	auto sprite = env.root.create(AseSpriteDesc{}).load(path);
	auto left = sprite->getAnimation("left");
	auto right = sprite->getAnimation("right");
	ASSERT_TRUE(left && right);
	ASSERT_EQ(3U, left->getClip().size());
	ASSERT_EQ(3U, right->getClip().size());
	auto a = left->getImageByIndex(2);
	auto b = right->getImageByIndex(0);
	const auto id = a.id();
	ASSERT_NE(id, b.id());
	const auto revA = a->getRevision();
	const auto revB = b->getRevision();
	const auto pixel = 30 * 88 + 40;
	EXPECT_TRUE(PixelEquals(a->getImage()[pixel], 70, 80, 200, 255));
	EXPECT_TRUE(PixelEquals(b->getImage()[pixel], 70, 80, 200, 255));
	RGBAInfo changed(1, 2, 3, 255);
	a->setPixel(40, 30, changed);
	EXPECT_GT(a->getRevision(), revA);
	EXPECT_TRUE(PixelEquals(a->getImage()[pixel], 1, 2, 3, 255));
	EXPECT_EQ(revB, b->getRevision());
	EXPECT_TRUE(PixelEquals(b->getImage()[pixel], 70, 80, 200, 255));
	left->clearClip();
	trace.check(env.memory, id, 1, 0);
	a = {};
	trace.check(env.memory, id, 0, 1);
	right->resetPlayback(TimePoint{});
	EXPECT_EQ(b.id(), right->getCurrentImage(TimePoint{}).id());
	EXPECT_EQ(right->getImageByIndex(1).id(), right->getCurrentImage(TimePoint{} + 100ms).id());
}

TEST(SpriteOwnership, ConcurrentOptionsAndManagers)
{
	ScopedTempDir dir("concurrent");
	const auto path = dir.path() / "source.aseprite";
	const auto keyed = dir.path() / "key.ifsprite";
	const auto raw = dir.path() / "raw.ifsprite";
	ASSERT_TRUE(WriteSyntheticCharaAseFile(path));
	ASSERT_TRUE(WriteTextFile(keyed, "sprite=" + path.string() + "\nTransparentKeyRGB=#00FF00FF\n"));
	ASSERT_TRUE(WriteTextFile(raw, "sprite=" + path.string() + "\n"));
	const auto original = ReadBytesFromFile(path);
	ScopedResourceManagers env;
	auto ase = env.root.create(AseSpriteDesc{});
	auto cfg = env.root.create(IfspriteSpriteDesc{});
	std::barrier gate(3);
	auto load = [&](bool key)
	{
		gate.arrive_and_wait();
		auto sprite = ase.load(path, { key, RGBAInfo(0, 255, 0, 255) });
		auto configured = cfg.load(key ? keyed : raw);
		for (const auto& item : { sprite, configured })
		{
			EXPECT_TRUE(Access::belongs(item, env.memory));
			auto frame = item->getAnimation("idle")->getImageByIndex(0);
			EXPECT_TRUE(Access::belongs(frame, env.memory));
			EXPECT_EQ(key ? 0 : 255, frame->getImage()[0].a);
		}
		return sprite;
	};
	auto one = std::async(std::launch::async, load, true);
	auto two = std::async(std::launch::async, load, false);
	{
		ScopedResourceManagers other;
		auto factory = other.root.create(AseSpriteDesc{});
		gate.arrive_and_wait();
		EXPECT_THROW(factory.load(dir.path() / "missing.ase"), std::exception);
		EXPECT_TRUE(other.empty());
		Support::ClipFiles files;
		ASSERT_NO_FATAL_FAILURE(files.write(true));
		std::filesystem::resize_file(files.blue, std::filesystem::file_size(files.blue) - 1);
		auto config = other.root.create(IfspriteSpriteDesc{});
		unsigned __int32 released = 0;
		Support::ImageLifetime trace;
		trace.mOnRelease = [&released]() { ++released; };
		EXPECT_THROW(config.load(files.config), std::exception);
		EXPECT_EQ(3U, released);
		EXPECT_TRUE(other.empty());
		ASSERT_NO_FATAL_FAILURE(files.repair());
		{
			auto repaired = config.load(files.config);
			EXPECT_TRUE(Access::belongs(repaired->getRenderingTarget(), other.memory));
		}
		EXPECT_TRUE(other.empty());
		auto retry = factory.load(path);
		EXPECT_TRUE(Access::belongs(retry, other.memory));
		EXPECT_TRUE(Access::belongs(retry->getRenderingTarget(), other.memory));
	}
	auto a = one.get();
	auto b = two.get();
	EXPECT_NE(a.id(), b.id());
	EXPECT_EQ(0, a->getRenderingTarget()->getImage()[0].a);
	EXPECT_EQ(255, b->getRenderingTarget()->getImage()[0].a);
	EXPECT_EQ(original, ReadBytesFromFile(path));
}

namespace
{
	using Support::ClipFiles;

	struct ThrowingFactory
	{
		struct Desc { using Factory = ThrowingFactory; };

		ThrowingFactory(Mem::IFMemory& manager, const Desc&)
		{
			auto child = manager.create<Animation>();
			throw std::runtime_error("Factory construction failed");
		}
	};
}

TEST(SpriteOwnership, NestedRollbackAndRetry)
{
	using namespace Mem::Detail;
	ClipFiles files;
	files.write(true);
	enum class Failure { Clip, Config, AnimationCtor, SpriteCtor, Allocation, Factory };
	for (auto fault : { Failure::Clip, Failure::Config, Failure::AnimationCtor, Failure::SpriteCtor,
		Failure::Allocation, Failure::Factory })
	{
		SCOPED_TRACE(static_cast<int>(fault));
		ScopedResourceManagers env;
		// Five live slots, plus exactly four images, two animations and a sprite.
		Access::limit(env.memory, 12, 4095, 32);
		auto clips = env.root.create(AnimationDesc{});
		auto sprites = env.root.create(IfspriteSpriteDesc{});
		auto old = env.memory.create<Animation>();
		old->setFrameDuration(100ms);
		old->setClip({ env.memory.create<Image>(), env.memory.create<Image>(), env.memory.create<Image>() }, TimePoint{});
		auto target = env.memory.create<Sprite>();
		target->apply({ { { "old", old } }, "old", ScaleMode::Repeat });
		const auto targetId = target.id();
		ASSERT_EQ(old->getImageByIndex(1).id(), old->getCurrentImage(TimePoint{} + 150ms).id());
		Mem::Handle<Image> blocker;
		if (fault == Failure::Allocation)
			blocker = env.memory.create<Image>();
		if (fault == Failure::Clip || fault == Failure::Config)
			Support::TruncateLastBmp24Row(files.blue, 4);
		std::vector<Snapshot> baseline;
		const auto capacity = Access::read(env.memory).capacity;
		for (std::uint32_t i = 0; i < capacity; ++i)
			baseline.push_back(Access::read(env.memory, i));

		CreationTrace trace{ &env.memory, fault == Failure::AnimationCtor ? typeid(Animation) : typeid(Sprite) };
		trace.failConstruction = fault == Failure::AnimationCtor || fault == Failure::SpriteCtor;
		{
			auto previous = std::exchange(g_creationTrace, &trace);
			ScopeExit restore([&]() { g_creationTrace = previous; });
			if (fault == Failure::Factory)
				EXPECT_THROW((void)env.root.create(ThrowingFactory::Desc{}), std::runtime_error);
			else if (fault == Failure::Clip)
				EXPECT_THROW(old = clips.load(files.next), std::runtime_error);
			else if (fault == Failure::Allocation)
				EXPECT_THROW(target = sprites.load(files.config), std::length_error);
			else if (trace.failConstruction)
				EXPECT_THROW(target = sprites.load(files.config), std::bad_alloc);
			else
				EXPECT_THROW(target = sprites.load(files.config), std::runtime_error);
		}
		if (trace.failConstruction)
		{
			ASSERT_EQ(2U, trace.count);
			EXPECT_EQ(CreationEvent::Reserved, trace.events[0]);
			EXPECT_EQ(CreationEvent::RolledBack, trace.events[1]);
		}
		unsigned int released = 0;
		for (const auto& before : baseline)
		{
			const auto after = Access::read(env.memory, before.index);
			EXPECT_EQ(before.pending, after.pending);
			EXPECT_EQ(before.slot.phase, after.slot.phase);
			EXPECT_EQ(before.slot.owners, after.slot.owners);
			if (before.slot.phase == Phase::Alive)
			{
				EXPECT_EQ(before.type, after.type);
				EXPECT_EQ(before.slot.generation, after.slot.generation);
			}
			else if (before.slot.generation != after.slot.generation)
			{
				EXPECT_EQ(before.slot.generation + 1, after.slot.generation);
				++released;
			}
		}
		std::cout << "fault=" << static_cast<int>(fault) << " published_then_released=" << released << '\n';
		const unsigned int expected[] = { 1, 4, 2, 6, 6, 1 };
		EXPECT_EQ(expected[static_cast<int>(fault)], released);
		EXPECT_EQ(targetId, target.id());
		EXPECT_EQ(old.id(), target->getAnimation("old").id());
		EXPECT_EQ(ScaleMode::Repeat, target->getRenderingMode());
		EXPECT_EQ(old->getImageByIndex(1).id(), old->getCurrentImage(TimePoint{} + 199ms).id());
		EXPECT_EQ(old->getImageByIndex(2).id(), old->getCurrentImage(TimePoint{} + 200ms).id());
		for (const auto& path : { files.red, files.blue, files.first, files.next, files.config })
			EXPECT_TRUE(Support::CanReopenExclusively(path));
		blocker = {};
		files.repair();
		if (fault == Failure::Clip)
			EXPECT_TRUE(PixelEquals(clips.load(files.next)->getImageByIndex(1)->getImage()[0], 0, 0, 255, 255));
		auto retry = sprites.load(files.config);
		auto red = retry->getAnimation("red");
		auto blue = retry->getAnimation("blue");
		ASSERT_TRUE(red && blue);
		EXPECT_TRUE(PixelEquals(blue->getImageByIndex(1)->getImage()[0], 0, 0, 255, 255));
		std::set<Mem::ObjectID> ids{ retry.id(), red.id(), blue.id() };
		for (const auto& anim : { red, blue })
			for (const auto& frame : anim->getClip())
				EXPECT_TRUE(ids.insert(frame.id()).second);
		EXPECT_EQ(7U, ids.size());
		EXPECT_EQ(capacity, Access::read(env.memory).capacity);
	}
}

TEST(SpriteOwnership, FailedHandleCopiesLeaveSelectionAndPlaybackIntact)
{
	ScopedResourceManagers env;
	Access::limit(env.memory, 16, 4095, 3);
	auto current = env.memory.create<Animation>();
	current->setFrameDuration(100ms);
	current->setClip({ env.memory.create<Image>(), env.memory.create<Image>(), env.memory.create<Image>() }, TimePoint{});
	Sprite sprite;
	sprite.apply({ { { "playing", current } }, "playing" });
	EXPECT_EQ(current->getImageByIndex(1).id(), current->getCurrentImage(TimePoint{} + 150ms).id());

	Animation::Clip replacement{ env.memory.create<Image>(), env.memory.create<Image>() };
	auto holder = replacement.back();
	auto last = holder;
	EXPECT_THROW(current->setClip(replacement, TimePoint{} + 175ms), std::overflow_error);
	Support::ImageLifetime trace;
	trace.check(env.memory, replacement.front().id(), 1, 0);
	trace.check(env.memory, last.id(), 3, 0);

	auto next = env.memory.create<Animation>();
	Isatronia::Sprite::SpriteLoadResult result{ { { "next", next } }, "next" };
	auto pinned = next;
	EXPECT_THROW(sprite.apply(result), std::overflow_error);
	EXPECT_EQ(current.id(), sprite.getAnimation("playing").id());
	EXPECT_FALSE(sprite.getAnimation("next"));
	EXPECT_EQ(current->getImageByIndex(1).id(), current->getCurrentImage(TimePoint{} + 199ms).id());
	EXPECT_EQ(current->getImageByIndex(2).id(), current->getCurrentImage(TimePoint{} + 200ms).id());
	last = {};
	pinned = {};
	next->setFrameDuration(1h);
	next->setClip(replacement);
	sprite.apply(result);
	EXPECT_EQ(replacement.front().id(), sprite.getRenderingTarget().id());
}
