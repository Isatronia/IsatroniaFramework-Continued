//--------------------------------------------------------------------------------------
// File: SpriteLoaderTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <cmath>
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
#include "Isatronia/Sprite/IfspriteSpriteLoader.h"
#include "Isatronia/Sprite/Sprite.h"
#include "Isatronia/Sprite/SpriteLoader.h"
#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/ScopedTempDir.h"
#include "Support/SyntheticAseBuilder.h"
#include "Support/SyntheticImageBuilder.h"

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::AnimationLoader;
	using Isatronia::Resource::AnimationManager;
	using Isatronia::Resource::AseDocument;
	using Isatronia::Resource::AseLoader;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageLoader;
	using Isatronia::Resource::ImageManager;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::Sprite::IfspriteSpriteLoader;
	using Isatronia::Sprite::Sprite;
	using Isatronia::Sprite::SpriteLoadResult;
	using Isatronia::Sprite::SpriteLoaderFactory;
	using Isatronia::TestSupport::HasLeakedResourceSlots;
	using Isatronia::TestSupport::PixelEquals;
	using Isatronia::TestSupport::ReadBytesFromFile;
	using Isatronia::TestSupport::ResetResourceManagers;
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

	class SentinelImageLoader : public ImageLoader
	{
	public:
		explicit SentinelImageLoader(bool& calledFlag)
			: _mCalled(calledFlag)
		{
			return;
		}

		std::pair<size_t, Image&> load(std::filesystem::path) override
		{
			_mCalled = true;
			throw std::runtime_error("SENTINEL_LOADER_CALLED");
		}

	private:
		bool& _mCalled;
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
	SpriteLoaderFactory::getInstance().initializeDefault();

	const std::filesystem::path assetPath = tempDir.path() / "chara.ase";
	ASSERT_TRUE(WriteSyntheticCharaAseFile(assetPath));

	const std::filesystem::path invalidKeyPath = tempDir.path() / "invalid_key.ifsprite";
	ASSERT_TRUE(WriteTextFile(
		invalidKeyPath,
		"mode=fixed\nsprite=" + assetPath.string() + "\nTransparentKeyRGB=#GGGGGGGG\n"));
	EXPECT_THROW(SpriteLoaderFactory::getInstance().load(invalidKeyPath), std::exception);

	const std::filesystem::path mixedPath = tempDir.path() / "mixed.ifsprite";
	ASSERT_TRUE(WriteTextFile(
		mixedPath,
		"mode=fixed\nsprite=" + assetPath.string() + "\nclip idle=" + (tempDir.path() / "missing.ifclip").string() + "\n"));
	EXPECT_THROW(SpriteLoaderFactory::getInstance().load(mixedPath), std::exception);

	const std::filesystem::path nonAsePath = tempDir.path() / "non_ase.ifsprite";
	ASSERT_TRUE(WriteTextFile(
		nonAsePath,
		"mode=fixed\nsprite=" + (tempDir.path() / "image.bmp").string() + "\n"));
	EXPECT_THROW(SpriteLoaderFactory::getInstance().load(nonAsePath), std::exception);
}

TEST(SpriteIntegration, SyntheticAseAndBmpClipSprites)
{
	ScopedResourceManagers managers;
	ScopedTempDir tempDir("spr_int");
	SpriteLoaderFactory::getInstance().initializeDefault();

	const std::filesystem::path assetPath = tempDir.path() / "chara.ase";
	ASSERT_TRUE(WriteSyntheticCharaAseFile(assetPath));
	const std::filesystem::path configPath = tempDir.path() / "charaSprite.ifsprite";
	ASSERT_TRUE(WriteTextFile(
		configPath,
		"mode=fixed\nsprite=" + assetPath.string() + "\nTransparentKeyRGB=#00FF00FF\n"));

	AseDocument document = AseLoader::load(assetPath);

	// Direct .ase sprite and loadSpriteFromFile facade.
	{
		Sprite sprite = SpriteLoaderFactory::create(assetPath);
		ScopeExit cleanupSprite([&sprite]() { sprite.finalize(); });
		EXPECT_EQ(ScaleMode::Fixed, sprite.getRenderingMode());

		for (size_t tagIndex = 0; tagIndex < document.tags.size(); ++tagIndex)
		{
			std::string tagName = document.tags[tagIndex].name;
			ObserverPtr<Animation> animation = sprite.getAnimObsPtr(tagName);
			ASSERT_TRUE(animation.isValid());
			const size_t expectedClipSize =
				static_cast<size_t>(document.tags[tagIndex].toFrame - document.tags[tagIndex].fromFrame + 1);
			EXPECT_EQ(expectedClipSize, animation->getClip().size());

			sprite.setCurrentAnimClip(tagName);
			EXPECT_TRUE(sprite.getRenderingTarget().isValid());
		}

		Sprite facadeSprite;
		ScopeExit cleanupFacade([&facadeSprite]() { facadeSprite.finalize(); });
		facadeSprite.loadSpriteFromFile(assetPath);
		EXPECT_EQ(ScaleMode::Fixed, facadeSprite.getRenderingMode());
	}

	// Config-driven .ifsprite wrapping synthetic .ase applies TransparentKeyRGB.
	{
		Sprite configSprite = SpriteLoaderFactory::create(configPath);
		ScopeExit cleanupConfig([&configSprite]() { configSprite.finalize(); });
		std::string idleName = "idle";
		ObserverPtr<Animation> idleAnimation = configSprite.getAnimObsPtr(idleName);
		ASSERT_TRUE(idleAnimation.isValid());
		ObserverPtr<Image> idleImage = idleAnimation->getImageByIndex(0);
		ASSERT_TRUE(idleImage.isValid());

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

		Sprite bmpSprite = SpriteLoaderFactory::create(bmpConfigPath);
		ScopeExit cleanupBmp([&bmpSprite]() { bmpSprite.finalize(); });
		std::string clipName = "idle";
		ObserverPtr<Animation> bmpAnimation = bmpSprite.getAnimObsPtr(clipName);
		ASSERT_TRUE(bmpAnimation.isValid());
		ObserverPtr<Image> bmpImage = bmpAnimation->getImageByIndex(0);
		ASSERT_TRUE(bmpImage.isValid());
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
	ResetResourceManagers();
	ImageManager::initialize();
	AnimationManager::initialize();
	ScopeExit managerCleanup([]()
	{
		AnimationManager::finalize();
		ImageManager::finalize();
		ImageManager::setLoader(nullptr);
		AnimationManager::setLoader(std::make_unique<AnimationLoader>());
	});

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

	// Verify AnimationLoader does NOT clobber global ImageManager loader.
	bool sentinelHit = false;
	ImageManager::setLoader(std::make_unique<SentinelImageLoader>(sentinelHit));
	ScopeExit restoreLoader([]() { ImageManager::setLoader(nullptr); });

	{
		AnimationLoader animLoader;
		std::pair<size_t, Animation&> loadedAnim = animLoader.load(mixedClipPath);
		const size_t animId = loadedAnim.first;
		ScopeExit releaseAnim([animId]() { AnimationManager::release(animId); });

		EXPECT_FALSE(sentinelHit);
		ASSERT_EQ(4U, loadedAnim.second.getClip().size());
		EXPECT_LT(std::fabs(loadedAnim.second.getFrameRate() - 12.0f), 1.0f);

		ObserverPtr<Image> f0 = loadedAnim.second.getImageByIndex(0U);
		ObserverPtr<Image> f1 = loadedAnim.second.getImageByIndex(1U);
		ObserverPtr<Image> f2 = loadedAnim.second.getImageByIndex(2U);
		ObserverPtr<Image> f3 = loadedAnim.second.getImageByIndex(3U);
		ASSERT_NE(nullptr, f0.get());
		ASSERT_NE(nullptr, f1.get());
		ASSERT_NE(nullptr, f2.get());
		ASSERT_NE(nullptr, f3.get());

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
	EXPECT_FALSE(HasLeakedResourceSlots(16U));

	// Confirm global sentinel loader is still intact.
	bool sentinelThrew = false;
	try
	{
		std::pair<size_t, Image&> unexpected = ImageManager::load(pngPath);
		ImageManager::release(unexpected.first);
	}
	catch (const std::runtime_error& ex)
	{
		sentinelThrew = (std::string("SENTINEL_LOADER_CALLED") == ex.what());
	}
	EXPECT_TRUE(sentinelHit);
	EXPECT_TRUE(sentinelThrew);

	// Mixed .ifsprite with whitespace around '=', Repeat mode, TransparentKeyRGB, and revision bump.
	ASSERT_TRUE(WriteTextFile(
		spritePath,
		"mode = repeat\nTransparentKeyRGB = #FF00FFFF\nclip idle = " + mixedClipPath.string() + "\n"));
	{
		IfspriteSpriteLoader spriteLoader;
		SpriteLoadResult result = spriteLoader.load(spritePath);
		ScopeExit releaseSprite([&result]()
		{
			for (const auto& [name, animId] : result.animations)
			{
				(void)name;
				AnimationManager::release(animId);
			}
		});

		EXPECT_EQ(ScaleMode::Repeat, result.scaleMode);
		ASSERT_EQ(1U, result.animations.size());
		ASSERT_NE(result.animations.end(), result.animations.find("idle"));

		ObserverPtr<Animation> idleAnim = AnimationManager::get(result.animations["idle"]);
		ASSERT_NE(nullptr, idleAnim.get());
		ASSERT_EQ(4U, idleAnim->getClip().size());

		ObserverPtr<Image> bmpFrame = idleAnim->getImageByIndex(0U);
		ObserverPtr<Image> jpgFrame = idleAnim->getImageByIndex(1U);
		ObserverPtr<Image> jpegFrame = idleAnim->getImageByIndex(2U);
		ObserverPtr<Image> pngFrame = idleAnim->getImageByIndex(3U);
		ASSERT_NE(nullptr, bmpFrame.get());
		ASSERT_NE(nullptr, jpgFrame.get());
		ASSERT_NE(nullptr, jpegFrame.get());
		ASSERT_NE(nullptr, pngFrame.get());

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
	EXPECT_FALSE(HasLeakedResourceSlots(16U));

	// Error paths.
	ASSERT_TRUE(WriteTextFile(
		badKeySpritePath,
		"mode = fixed\nTransparentKeyRGB = NOTHEX\nclip idle = " + mixedClipPath.string() + "\n"));
	{
		IfspriteSpriteLoader spriteLoader;
		bool threw = false;
		std::string errorMessage;
		try
		{
			SpriteLoadResult unexpected = spriteLoader.load(badKeySpritePath);
			for (const auto& [name, animId] : unexpected.animations)
			{
				(void)name;
				AnimationManager::release(animId);
			}
		}
		catch (const std::exception& ex)
		{
			threw = true;
			errorMessage = ex.what();
		}
		EXPECT_TRUE(threw);
		EXPECT_NE(std::string::npos, errorMessage.find("TransparentKeyRGB"));
		EXPECT_FALSE(HasLeakedResourceSlots(16U));
	}

	ASSERT_TRUE(WriteTextFile(
		mixSpriteFirstPath,
		"mode = fixed\nsprite = missing.ase\nclip idle = " + mixedClipPath.string() + "\n"));
	{
		IfspriteSpriteLoader spriteLoader;
		bool threw = false;
		std::string errorMessage;
		try
		{
			SpriteLoadResult unexpected = spriteLoader.load(mixSpriteFirstPath);
			for (const auto& [name, animId] : unexpected.animations)
			{
				(void)name;
				AnimationManager::release(animId);
			}
		}
		catch (const std::exception& ex)
		{
			threw = true;
			errorMessage = ex.what();
		}
		EXPECT_TRUE(threw);
		EXPECT_NE(std::string::npos, errorMessage.find("cannot mix sprite and clip"));
		EXPECT_FALSE(HasLeakedResourceSlots(16U));
	}

	ASSERT_TRUE(WriteTextFile(
		mixClipFirstPath,
		"mode = fixed\nclip idle = " + mixedClipPath.string() + "\nsprite = missing.ase\n"));
	{
		IfspriteSpriteLoader spriteLoader;
		bool threw = false;
		std::string errorMessage;
		try
		{
			SpriteLoadResult unexpected = spriteLoader.load(mixClipFirstPath);
			for (const auto& [name, animId] : unexpected.animations)
			{
				(void)name;
				AnimationManager::release(animId);
			}
		}
		catch (const std::exception& ex)
		{
			threw = true;
			errorMessage = ex.what();
		}
		EXPECT_TRUE(threw);
		EXPECT_NE(std::string::npos, errorMessage.find("cannot mix sprite and clip"));
		EXPECT_FALSE(HasLeakedResourceSlots(16U));
	}

	// Duplicate clip releases previous animation ID without leak.
	ASSERT_TRUE(WriteTextFile(
		dupClipSpritePath,
		"mode = fixed\nclip idle = " + mixedClipPath.string() + "\nclip idle = " + singlePngClipPath.string() + "\n"));
	{
		IfspriteSpriteLoader spriteLoader;
		SpriteLoadResult result = spriteLoader.load(dupClipSpritePath);
		ScopeExit releaseSprite([&result]()
		{
			for (const auto& [name, animId] : result.animations)
			{
				(void)name;
				AnimationManager::release(animId);
			}
		});
		EXPECT_EQ(1U, result.animations.size());
		ObserverPtr<Animation> idleAnim = AnimationManager::get(result.animations["idle"]);
		ASSERT_NE(nullptr, idleAnim.get());
		EXPECT_EQ(1U, idleAnim->getClip().size());
	}
	EXPECT_FALSE(HasLeakedResourceSlots(16U));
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
		AnimationLoader animLoader;
		bool threw = false;
		try
		{
			std::pair<size_t, Animation&> unexpected = animLoader.load(clipCases[i].first);
			AnimationManager::release(unexpected.first);
		}
		catch (const std::exception&)
		{
			threw = true;
		}
		EXPECT_TRUE(threw);
		EXPECT_FALSE(HasLeakedResourceSlots(32U));
		const size_t imgProbe = ImageManager::alloc();
		const size_t animProbe = AnimationManager::alloc();
		ImageManager::release(imgProbe);
		AnimationManager::release(animProbe);
		EXPECT_EQ(1U, imgProbe);
		EXPECT_EQ(1U, animProbe);
	}

	// Sprite rollback: valid clip ok + failing clip bad.
	{
		ScopedResourceManagers managers;
		IfspriteSpriteLoader spriteLoader;
		bool threw = false;
		try
		{
			SpriteLoadResult unexpected = spriteLoader.load(spriteRollbackPath);
			for (const auto& [name, animId] : unexpected.animations)
			{
				(void)name;
				AnimationManager::release(animId);
			}
		}
		catch (const std::exception&)
		{
			threw = true;
		}
		EXPECT_TRUE(threw);
		EXPECT_FALSE(HasLeakedResourceSlots(32U));

		std::vector<size_t> imgProbes;
		for (size_t p = 0; p < 3U; ++p)
		{
			const size_t probeId = ImageManager::alloc();
			EXPECT_GE(probeId, 1U);
			EXPECT_LE(probeId, 3U);
			for (size_t prev : imgProbes)
			{
				EXPECT_NE(prev, probeId);
			}
			imgProbes.push_back(probeId);
		}
		for (size_t probeId : imgProbes)
		{
			ImageManager::release(probeId);
		}

		std::vector<size_t> animProbes;
		for (size_t p = 0; p < 2U; ++p)
		{
			const size_t probeId = AnimationManager::alloc();
			EXPECT_GE(probeId, 1U);
			EXPECT_LE(probeId, 2U);
			for (size_t prev : animProbes)
			{
				EXPECT_NE(prev, probeId);
			}
			animProbes.push_back(probeId);
		}
		for (size_t probeId : animProbes)
		{
			AnimationManager::release(probeId);
		}
	}
}
