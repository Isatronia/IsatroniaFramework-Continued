#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../IsatroniaFrame/Isatronia/Resource/AseLoader.h"
#include "../IsatroniaFrame/Isatronia/Sprite/Sprite.h"
#include "../IsatroniaFrame/Isatronia/Sprite/SpriteLoader.h"

using Isatronia::Resource::AseDocument;
using Isatronia::Resource::AseLoadOptions;
using Isatronia::Resource::AseLoader;
using Isatronia::Resource::AnimationManager;
using Isatronia::Resource::ImageManager;
using Isatronia::Resource::RGBAInfo;
using Isatronia::Sprite::ISpriteLoader;
using Isatronia::Sprite::Sprite;
using Isatronia::Sprite::SpriteLoaderFactory;
using Isatronia::Sprite::SpriteLoadResult;
using Isatronia::Sprite::SpriteLoadOptions;

#define TEST_CHECK(condition, message) \
	if ( !(condition) ) \
	{ \
		std::cout << "FAIL: " << message << " (line " << __LINE__ << ")" << std::endl; \
		return false; \
	}

class CDummySpriteLoader : public ISpriteLoader
{
public:
	SpriteLoadResult load(const std::filesystem::path&, const SpriteLoadOptions&) override
	{
		return SpriteLoadResult();
	}

	std::vector<std::string> getSupportedExtensions() const override
	{
		std::vector<std::string> extensions;
		extensions.push_back(".ase");
		return extensions;
	}
};

std::filesystem::path getSourcePath()
{
	std::filesystem::path sourcePath(__FILE__);
	if ( sourcePath.is_relative() )
	{
		sourcePath = std::filesystem::current_path() / sourcePath;
	}
	return sourcePath;
}

std::filesystem::path getAssetPath()
{
	return std::filesystem::weakly_canonical(getSourcePath().parent_path() / ".." / "rcs" / "chara" / "chara.ase");
}

std::filesystem::path getSpriteConfigPath()
{
	return std::filesystem::weakly_canonical(getSourcePath().parent_path() / ".." / "rcs" / "sprites" / "charaSprite.ifsprite");
}

AseLoadOptions makeGreenKeyOptions()
{
	AseLoadOptions options;
	options.hasTransparentKey = true;
	options.transparentKey = RGBAInfo(0, 255, 0, 255);
	return options;
}

bool testAseLoader()
{
	std::filesystem::path assetPath = getAssetPath();
	TEST_CHECK(std::filesystem::exists(assetPath), "chara.ase should exist");

	AseDocument document = AseLoader::load(assetPath, makeGreenKeyOptions());
	TEST_CHECK(11 == document.frames.size(), "chara.ase should contain 11 frames");
	TEST_CHECK(88 == document.width, "chara.ase width should be 88");
	TEST_CHECK(110 == document.height, "chara.ase height should be 110");
	TEST_CHECK(32 == document.colorDepth, "chara.ase should be 32-bit");
	TEST_CHECK(3 == document.tags.size(), "chara.ase should contain 3 tags");

	const size_t expectedPixelCount = static_cast<size_t>(document.width) * document.height;
	for ( size_t frameIndex = 0; frameIndex < document.frames.size(); ++frameIndex )
	{
		TEST_CHECK(100 == document.frames[frameIndex].durationMs, "every chara.ase frame duration should be 100ms");
		TEST_CHECK(expectedPixelCount == document.frames[frameIndex].pixels.size(), "every chara.ase frame should have full pixel storage");

		size_t visiblePixelCount = 0;
		for ( size_t pixelIndex = 0; pixelIndex < document.frames[frameIndex].pixels.size(); ++pixelIndex )
		{
			if ( 0 != document.frames[frameIndex].pixels[pixelIndex].a )
			{
				++visiblePixelCount;
			}
		}
		TEST_CHECK(0 < visiblePixelCount, "every chara.ase frame should have visible pixels after transparent key conversion");
	}

	for ( size_t frameIndex = 0; frameIndex < document.frames.size(); ++frameIndex )
	{
		for ( size_t pixelIndex = 0; pixelIndex < document.frames[frameIndex].pixels.size(); ++pixelIndex )
		{
			const RGBAInfo& pixel = document.frames[frameIndex].pixels[pixelIndex];
			if ( 0 == pixel.r && 255 == pixel.g && 0 == pixel.b )
			{
				TEST_CHECK(0 == pixel.a, "green key pixels should be fully transparent");
			}
		}
	}

	AseDocument rawDocument = AseLoader::load(assetPath);
	bool greenRemains = false;
	for ( size_t pixelIndex = 0; pixelIndex < rawDocument.frames[0].pixels.size(); ++pixelIndex )
	{
		const RGBAInfo& pixel = rawDocument.frames[0].pixels[pixelIndex];
		if ( 0 == pixel.r && 255 == pixel.g && 0 == pixel.b && 255 == pixel.a )
		{
			greenRemains = true;
			break;
		}
	}
	TEST_CHECK(greenRemains, "without a transparent key, green pixels should remain unchanged");

	TEST_CHECK("idle" == document.tags[0].name, "first tag should be idle");
	TEST_CHECK("lRun" == document.tags[1].name, "second tag should be lRun");
	TEST_CHECK("rRun" == document.tags[2].name, "third tag should be rRun");
	TEST_CHECK(0 == document.tags[0].fromFrame && 0 == document.tags[0].toFrame, "idle should use frame 0");
	TEST_CHECK(2 == document.tags[1].fromFrame && 5 == document.tags[1].toFrame, "lRun should use frames 2 through 5");
	TEST_CHECK(8 == document.tags[2].fromFrame && 10 == document.tags[2].toFrame, "rRun should use frames 8 through 10");
	return true;
}

bool testSpriteLoaderFactory()
{
	SpriteLoaderFactory::getInstance().initializeDefault();

	bool repeatedInitThrew = false;
	try
	{
		SpriteLoaderFactory::getInstance().initializeDefault();
	}
	catch ( const std::exception& )
	{
		repeatedInitThrew = true;
	}
	TEST_CHECK(!repeatedInitThrew, "repeated initializeDefault should not throw");

	TEST_CHECK(SpriteLoaderFactory::getInstance().isExtensionRegistered(".ase"), ".ase should be registered");
	TEST_CHECK(SpriteLoaderFactory::getInstance().isExtensionRegistered(".aseprite"), ".aseprite should be registered");
	TEST_CHECK(SpriteLoaderFactory::getInstance().isExtensionRegistered(".ifsprite"), ".ifsprite should be registered");
	TEST_CHECK(!SpriteLoaderFactory::getInstance().isExtensionRegistered(".unknown"), ".unknown should not be registered");

	bool threw = false;
	try
	{
		SpriteLoaderFactory::getInstance().load("missing_sprite.unknown");
	}
	catch ( const std::exception& )
	{
		threw = true;
	}
	TEST_CHECK(threw, "unknown extension should not route to a loader");

	threw = false;
	try
	{
		SpriteLoaderFactory::getInstance().registerLoader(std::make_unique<CDummySpriteLoader>());
	}
	catch ( const std::exception& )
	{
		threw = true;
	}
	TEST_CHECK(threw, "duplicate extension registration should throw");
	return true;
}

bool testSpriteConfigValidation()
{
	std::filesystem::path configPath = std::filesystem::temp_directory_path() / "IsatroniaFrame_invalid_key.ifsprite";
	{
		std::ofstream output(configPath);
		output << "mode=fixed" << std::endl;
		output << "sprite=" << getAssetPath().string() << std::endl;
		output << "TransparentKeyRGB=#GGGGGGGG" << std::endl;
	}
	bool threw = false;
	try
	{
		SpriteLoaderFactory::getInstance().load(configPath);
	}
	catch ( const std::exception& )
	{
		threw = true;
	}
	std::error_code removeError;
	std::filesystem::remove(configPath, removeError);
	TEST_CHECK(threw, "invalid TransparentKeyRGB should throw");

	configPath = std::filesystem::temp_directory_path() / "IsatroniaFrame_mixed.ifsprite";
	{
		std::ofstream output(configPath);
		output << "mode=fixed" << std::endl;
		output << "sprite=" << getAssetPath().string() << std::endl;
		output << "clip idle=" << ( std::filesystem::temp_directory_path() / "missing.ifclip" ).string() << std::endl;
	}
	threw = false;
	try
	{
		SpriteLoaderFactory::getInstance().load(configPath);
	}
	catch ( const std::exception& )
	{
		threw = true;
	}
	std::filesystem::remove(configPath, removeError);
	TEST_CHECK(threw, "mixed sprite and clip keys should throw");

	configPath = std::filesystem::temp_directory_path() / "IsatroniaFrame_non_ase.ifsprite";
	{
		std::ofstream output(configPath);
		output << "mode=fixed" << std::endl;
		output << "sprite=" << ( std::filesystem::temp_directory_path() / "image.bmp" ).string() << std::endl;
	}
	threw = false;
	try
	{
		SpriteLoaderFactory::getInstance().load(configPath);
	}
	catch ( const std::exception& )
	{
		threw = true;
	}
	std::filesystem::remove(configPath, removeError);
	TEST_CHECK(threw, "sprite key should reject non-ase files");
	return true;
}

bool testMalformedFiles()
{
	std::filesystem::path badMagicPath = std::filesystem::temp_directory_path() / "IsatroniaFrame_bad_magic.ase";
	{
		std::ofstream output(badMagicPath, std::ios::binary);
		std::vector<unsigned char> data(128, 0);
		data[0] = 128;
		data[1] = 0;
		data[2] = 0;
		data[3] = 0;
		data[4] = 0x42;
		data[5] = 0x41;
		output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
	}
	bool threw = false;
	try
	{
		AseLoader::load(badMagicPath);
	}
	catch ( const std::exception& )
	{
		threw = true;
	}
	std::error_code removeError;
	std::filesystem::remove(badMagicPath, removeError);
	TEST_CHECK(threw, "bad Aseprite magic should throw");

	std::filesystem::path truncatedPath = std::filesystem::temp_directory_path() / "IsatroniaFrame_truncated.ase";
	{
		std::ifstream input(getAssetPath(), std::ios::binary);
		std::vector<unsigned char> data(64);
		input.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
		std::ofstream output(truncatedPath, std::ios::binary);
		output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
	}
	threw = false;
	try
	{
		AseLoader::load(truncatedPath);
	}
	catch ( const std::exception& )
	{
		threw = true;
	}
	std::filesystem::remove(truncatedPath, removeError);
	TEST_CHECK(threw, "truncated Aseprite file should throw");
	return true;
}

bool testSpriteIntegration()
{
	std::filesystem::path assetPath = getAssetPath();
	AseDocument document = AseLoader::load(assetPath);

	ImageManager::initialize();
	AnimationManager::initialize();
	SpriteLoaderFactory::getInstance().initializeDefault();
	std::error_code removeError;

	bool passed = true;
	{
		Sprite sprite = SpriteLoaderFactory::create(assetPath);
		TEST_CHECK(Isatronia::Rendering::ScaleMode::Fixed == sprite.getRenderingMode(), "Ase sprite should use fixed rendering mode");

		for ( size_t tagIndex = 0; tagIndex < document.tags.size(); ++tagIndex )
		{
			std::string tagName = document.tags[tagIndex].name;
			Isatronia::Framework::ObserverPtr<Isatronia::Resource::Animation> animation = sprite.getAnimObsPtr(tagName);
			TEST_CHECK(animation.isValid(), "tag animation should be registered");
			size_t expectedClipSize = static_cast<size_t>(document.tags[tagIndex].toFrame - document.tags[tagIndex].fromFrame + 1);
			TEST_CHECK(expectedClipSize == animation->getClip().size(), "tag animation clip length should match tag range");

			sprite.setCurrentAnimClip(tagName);
			Isatronia::Framework::ObserverPtr<Isatronia::Resource::Image> target = sprite.getRenderingTarget();
			TEST_CHECK(target.isValid(), "rendering target should be valid after selecting tag");
		}

		Sprite facadeSprite;
		facadeSprite.loadSpriteFromFile(assetPath);
		TEST_CHECK(Isatronia::Rendering::ScaleMode::Fixed == facadeSprite.getRenderingMode(), "loadSpriteFromFile facade should also build a fixed-mode sprite");
		facadeSprite.finalize();
		sprite.finalize();
	}

	{
		Sprite configSprite = SpriteLoaderFactory::create(getSpriteConfigPath());
		std::string idleName = "idle";
		Isatronia::Framework::ObserverPtr<Isatronia::Resource::Animation> idleAnimation = configSprite.getAnimObsPtr(idleName);
		TEST_CHECK(idleAnimation.isValid(), "config-driven ase sprite should expose idle animation");
		Isatronia::Framework::ObserverPtr<Isatronia::Resource::Image> idleImage = idleAnimation->getImageByIndex(0);
		TEST_CHECK(idleImage.isValid(), "config-driven ase idle image should be valid");

		const std::vector<RGBAInfo>& rawPixels = document.frames[0].pixels;
		const std::vector<RGBAInfo>& configPixels = idleImage->getImage();
		TEST_CHECK(rawPixels.size() == configPixels.size(), "config-driven ase sprite image size should match raw frame");

		bool greenKeyApplied = true;
		size_t greenPixelCount = 0;
		for ( size_t pixelIndex = 0; pixelIndex < configPixels.size(); ++pixelIndex )
		{
			const RGBAInfo& rawPixel = rawPixels[pixelIndex];
			if ( 0 == rawPixel.r && 255 == rawPixel.g && 0 == rawPixel.b )
			{
				++greenPixelCount;
				if ( 0 != configPixels[pixelIndex].a )
				{
					greenKeyApplied = false;
				}
			}
		}
		TEST_CHECK(0 < greenPixelCount, "chara.ase raw frame should contain green key pixels");
		TEST_CHECK(greenKeyApplied, "config-driven ase sprite should apply TransparentKeyRGB");
		configSprite.finalize();
	}

	{
		std::filesystem::path bmpPath = std::filesystem::temp_directory_path() / "IsatroniaFrame_key_test.bmp";
		std::filesystem::path clipPath = std::filesystem::temp_directory_path() / "IsatroniaFrame_key_test.ifclip";
		std::filesystem::path configPath = std::filesystem::temp_directory_path() / "IsatroniaFrame_key_test.ifsprite";
		{
			BITMAPFILEHEADER fileHeader = { 0 };
			fileHeader.bfType = 0x4D42;
			fileHeader.bfSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 4;
			fileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
			BITMAPINFOHEADER infoHeader = { 0 };
			infoHeader.biSize = sizeof(BITMAPINFOHEADER);
			infoHeader.biWidth = 1;
			infoHeader.biHeight = 1;
			infoHeader.biPlanes = 1;
			infoHeader.biBitCount = 32;
			infoHeader.biSizeImage = 4;

			std::ofstream output(bmpPath, std::ios::binary);
			output.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
			output.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
			unsigned char pixelData[4] = { 0, 0, 255, 255 };
			output.write(reinterpret_cast<const char*>(pixelData), sizeof(pixelData));
		}
		{
			std::ofstream output(clipPath);
			output << "path=" << std::filesystem::temp_directory_path().string() << "\\" << std::endl;
			output << "framerate=1" << std::endl;
			output << "anim=IsatroniaFrame_key_test.bmp" << std::endl;
		}
		{
			std::ofstream output(configPath);
			output << "mode=fixed" << std::endl;
			output << "clip idle=" << clipPath.string() << std::endl;
			output << "TransparentKeyRGB=#FF0000FF" << std::endl;
		}

		Sprite bmpSprite = SpriteLoaderFactory::create(configPath);
		std::string clipName = "idle";
		Isatronia::Framework::ObserverPtr<Isatronia::Resource::Animation> bmpAnimation = bmpSprite.getAnimObsPtr(clipName);
		TEST_CHECK(bmpAnimation.isValid(), "bmp clip animation should be registered");
		Isatronia::Framework::ObserverPtr<Isatronia::Resource::Image> bmpImage = bmpAnimation->getImageByIndex(0);
		TEST_CHECK(bmpImage.isValid(), "bmp clip image should be valid");
		const RGBAInfo& pixel = (*bmpImage)[0];
		TEST_CHECK(0 == pixel.a, "BMP transparent key should make red pixel transparent");
		TEST_CHECK(0 == pixel.r && 0 == pixel.g && 0 == pixel.b, "BMP transparent key should clear RGB");
		bmpSprite.finalize();

		std::filesystem::remove(bmpPath, removeError);
		std::filesystem::remove(clipPath, removeError);
		std::filesystem::remove(configPath, removeError);
	}

	AnimationManager::finalize();
	ImageManager::finalize();
	return passed;
}

int main()
{
	try
	{
		bool passed = true;
		passed = testAseLoader() && passed;
		passed = testSpriteLoaderFactory() && passed;
		passed = testSpriteConfigValidation() && passed;
		passed = testMalformedFiles() && passed;
		passed = testSpriteIntegration() && passed;
		std::cout << (passed ? "All AseLoader tests passed." : "AseLoader tests failed.") << std::endl;
		return passed ? 0 : 1;
	}
	catch ( const std::exception& exception )
	{
		std::cout << "FATAL: " << exception.what() << std::endl;
		return 2;
	}
	catch ( ... )
	{
		std::cout << "FATAL: unknown exception" << std::endl;
		return 2;
	}
}
