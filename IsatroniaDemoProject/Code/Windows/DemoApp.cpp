//--------------------------------------------------------------------------------------
// File: DemoApp.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "DemoApp.h"

#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "Isatronia/Platform/DDApp.h"
#include "Isatronia/Platform/D3D12App.h"
#include "Isatronia/Rendering/RenderTypes.h"
#include "Isatronia/Resource/Animation.h"
#include "Isatronia/Resource/AseLoader.h"
#include "Isatronia/Resource/Image.h"
#include "Isatronia/Resource/ImageInfo.h"
#include "Isatronia/Resource/RGBInfo.h"
#include "Isatronia/Sprite/SpriteLoader.h"

template<typename Backend>
DemoApp<Backend>::~DemoApp()
{
	if (mSmokeSpriteLoaded)
	{
		mSmokeSprite.finalize();
		mSmokeSpriteLoaded = false;
	}
	if (mSmokeManagersInitialized)
	{
		Isatronia::Resource::AnimationManager::finalize();
		mSmokeManagersInitialized = false;
	}
	Isatronia::Resource::ImageManager::finalize();
}

template<typename Backend>
void DemoApp<Backend>::setAssetRoot(const std::filesystem::path& assetRoot)
{
	mAssetRoot = assetRoot;
}

template<typename Backend>
std::filesystem::path DemoApp<Backend>::resolveAssetRoot() const
{
	if (!mAssetRoot.empty())
	{
		return mAssetRoot;
	}
	const std::filesystem::path cwd = std::filesystem::current_path();
	if (std::filesystem::exists(cwd / "rcs"))
	{
		return cwd;
	}
	return cwd.parent_path();
}

template<typename Backend>
void DemoApp<Backend>::loadSmokeTestAssets()
{
	const std::filesystem::path assetRoot = resolveAssetRoot();
	const std::filesystem::path asePath = assetRoot / "rcs" / "chara" / "chara.ase";
	const std::filesystem::path spriteConfigPath = assetRoot / "rcs" / "sprites" / "charaSprite.ifsprite";

	if (!std::filesystem::exists(asePath))
	{
		throw std::runtime_error("Missing required smoke-test asset: " + asePath.string());
	}
	if (!std::filesystem::exists(spriteConfigPath))
	{
		throw std::runtime_error("Missing required smoke-test asset: " + spriteConfigPath.string());
	}

	Isatronia::Resource::AseLoadOptions keyOptions;
	keyOptions.hasTransparentKey = true;
	keyOptions.transparentKey = Isatronia::Resource::RGBAInfo(0, 255, 0, 255);

	Isatronia::Resource::AseDocument document;
	try
	{
		document = Isatronia::Resource::AseLoader::load(asePath, keyOptions);
	}
	catch (const std::exception& ex)
	{
		throw std::runtime_error("Invalid smoke-test asset '" + asePath.string() + "': " + ex.what());
	}

	if (11U != document.frames.size()
		|| 88 != document.width
		|| 110 != document.height
		|| 32 != document.colorDepth
		|| 3U != document.tags.size())
	{
		throw std::runtime_error("Unexpected character asset metadata in: " + asePath.string());
	}

	Isatronia::Resource::AnimationManager::initialize();
	mSmokeManagersInitialized = true;
	Isatronia::Sprite::SpriteLoaderFactory::getInstance().initializeDefault();

	try
	{
		mSmokeSprite = Isatronia::Sprite::SpriteLoaderFactory::create(spriteConfigPath);
		mSmokeSpriteLoaded = true;
	}
	catch (const std::exception& ex)
	{
		throw std::runtime_error("Invalid smoke-test sprite config '" + spriteConfigPath.string() + "': " + ex.what());
	}

	std::string idleName = "idle";
	Isatronia::Framework::ObserverPtr<Isatronia::Resource::Animation> idleAnimation =
		mSmokeSprite.getAnimObsPtr(idleName);
	if (!idleAnimation.isValid())
	{
		throw std::runtime_error("Smoke-test sprite missing 'idle' animation: " + spriteConfigPath.string());
	}

	mSmokeSprite.setCurrentAnimClip(idleName);
	Isatronia::Framework::ObserverPtr<Isatronia::Resource::Image> target = mSmokeSprite.getRenderingTarget();
	if (!target.isValid() || !target->isLoaded())
	{
		throw std::runtime_error("Smoke-test sprite 'idle' frame is invalid: " + spriteConfigPath.string());
	}

	mSmokeSpriteWidth = target->getImageInfo().getWidth();
	mSmokeSpriteHeight = target->getImageInfo().getHeight();
	if (0 >= mSmokeSpriteWidth || 0 >= mSmokeSpriteHeight)
	{
		throw std::runtime_error("Smoke-test sprite frame has invalid dimensions: " + spriteConfigPath.string());
	}

	const std::vector<Isatronia::Resource::RGBAInfo>& pixels = target->getImage();
	mSmokeSampleValid = false;
	for (__int32 y = 0; y < mSmokeSpriteHeight && !mSmokeSampleValid; ++y)
	{
		for (__int32 x = 0; x < mSmokeSpriteWidth; ++x)
		{
			const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(mSmokeSpriteWidth) + static_cast<size_t>(x);
			if (idx < pixels.size() && 255 == pixels[idx].a)
			{
				const Isatronia::Resource::RGBAInfo& px = pixels[idx];
				const bool matchesDarkChecker = (36 == px.r && 72 == px.g && 96 == px.b);
				const bool matchesLightChecker = (140 == px.r && 196 == px.g && 220 == px.b);
				if (!matchesDarkChecker && !matchesLightChecker)
				{
					mSmokeSampleX = x;
					mSmokeSampleY = y;
					mSmokeSampleValid = true;
					break;
				}
			}
		}
	}

	if (!mSmokeSampleValid)
	{
		throw std::runtime_error("Smoke-test sprite has no visible non-checkerboard pixels: " + spriteConfigPath.string());
	}
}

template<typename Backend>
void DemoApp<Backend>::initialize()
{
	if (this->mSmokeTest)
	{
		Isatronia::Resource::ImageManager::initialize();
		loadSmokeTestAssets();
		Backend::initialize();
	}
	else
	{
		Backend::initialize();
		Isatronia::Resource::ImageManager::initialize();
	}

	mCheckerboardId = Isatronia::Resource::ImageManager::alloc();
	auto image = Isatronia::Resource::ImageManager::get(mCheckerboardId);
	if ( !image.isValid() )
	{
		return;
	}

	constexpr int TileSize = 64;
	Isatronia::Resource::ImageInfo info;
	POINT size = { TileSize, TileSize };
	info.setSize(size);
	info.setBitCnt(TileSize * TileSize * 4);
	info.setColorDepth(32);
	info.setRGBA(true);

	std::vector<Isatronia::Resource::RGBAInfo> pixels(static_cast<size_t>(TileSize) * TileSize);
	for ( int y = 0; y < TileSize; ++y )
	{
		for ( int x = 0; x < TileSize; ++x )
		{
			const bool dark = ( ( x / 8 ) + ( y / 8 ) ) % 2 == 0;
			pixels[y * TileSize + x] = dark
				? Isatronia::Resource::RGBAInfo(36, 72, 96)
				: Isatronia::Resource::RGBAInfo(140, 196, 220);
		}
	}

	image->setImage(&info, std::move(pixels));
	image->setLoadState(true);
}

template<typename Backend>
void DemoApp<Backend>::update(const Isatronia::Framework::Timer& timer)
{
	using Isatronia::Rendering::ReadbackRequestResult;
	ReadbackRequestResult request = ReadbackRequestResult::Unavailable;
	if (this->mSmokeTest)
	{
		request = this->mRenderingContext->requestNextFrameReadback();
		if (ReadbackRequestResult::Unavailable == request)
		{
			throw std::runtime_error("Smoke-test rendering context unavailable.");
		}
	}

	this->mRenderingContext->beginFrame();
	draw(timer);
	this->mRenderingContext->present();
	this->mRenderingContext->endFrame();

	if (this->mSmokeTest)
	{
		const Isatronia::Rendering::FrameTimingRecord timing = this->mRenderingContext->lastFrameTiming();
		if (Isatronia::Rendering::FramePresentStatus::Succeeded != timing.status)
		{
			throw std::runtime_error("Smoke-test frame presentation failed.");
		}

		if (ReadbackRequestResult::Unsupported == request)
		{
			std::fputs("Smoke test checked presentation status only. CPU readback unsupported.\n", stderr);
		}
		else
		{
			Isatronia::Rendering::ReadbackImage readback;
			if (!this->mRenderingContext->takeLastReadback(readback) || timing.frameIndex != readback.frameIndex)
			{
				throw std::runtime_error("Smoke-test readback missing or from a different frame.");
			}
			const unsigned __int32 checkX = static_cast<unsigned __int32>(16 + mSmokeSampleX);
			const unsigned __int32 checkY = static_cast<unsigned __int32>(16 + mSmokeSampleY);
			if (checkX >= readback.width || checkY >= readback.height)
			{
				throw std::runtime_error("Smoke-test sprite sample lies outside readback bounds.");
			}
			const size_t offset =
				(static_cast<size_t>(checkY) * static_cast<size_t>(readback.width) + static_cast<size_t>(checkX)) * 4U;
			const unsigned __int8 r = readback.rgbaPixels[offset + 0];
			const unsigned __int8 g = readback.rgbaPixels[offset + 1];
			const unsigned __int8 b = readback.rgbaPixels[offset + 2];
			const bool isDarkChecker = (36 == r && 72 == g && 96 == b);
			const bool isLightChecker = (140 == r && 196 == g && 220 == b);
			if (isDarkChecker || isLightChecker)
			{
				throw std::runtime_error("Smoke-test frame rendered only checkerboard at sprite location.");
			}
		}
	}
}

template<typename Backend>
void DemoApp<Backend>::draw(const Isatronia::Framework::Timer& timer)
{
	(void)timer;
	auto image = Isatronia::Resource::ImageManager::get(mCheckerboardId);
	if ( image.isValid() && image->isLoaded() )
	{
		const RECT destination = { 0, 0, this->mClientWidth, this->mClientHeight };
		this->mRenderingContext->submit({ image, destination, Isatronia::Rendering::ScaleMode::Repeat });
	}

	if (this->mSmokeTest && mSmokeSpriteLoaded)
	{
		auto spriteImage = mSmokeSprite.getRenderingTarget();
		if (spriteImage.isValid() && spriteImage->isLoaded())
		{
			const RECT spriteDest = { 16, 16, 16 + mSmokeSpriteWidth, 16 + mSmokeSpriteHeight };
			this->mRenderingContext->submit({ spriteImage, spriteDest, Isatronia::Rendering::ScaleMode::Fixed });
		}
	}
}

template class DemoApp<Isatronia::Windows::DDApp>;
template class DemoApp<Isatronia::Windows::D3D12App>;
