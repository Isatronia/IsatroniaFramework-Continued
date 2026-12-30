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
#include <utility>
#include <vector>

#include "Isatronia/Rendering/RenderTypes.h"
#include "Isatronia/Resource/Animation.h"
#include "Isatronia/Resource/AseLoader.h"
#include "Isatronia/Resource/Image.h"
#include "Isatronia/Resource/ImageInfo.h"
#include "Isatronia/Resource/RGBInfo.h"
#include "Isatronia/Sprite/IfspriteSpriteLoader.h"

namespace
{
	class CheckerboardFactory;
	struct CheckerboardDesc
	{
		using Factory = CheckerboardFactory;
	};

	class CheckerboardFactory final : private Isatronia::Memory::IFFactoryBase
	{
	public:
		CheckerboardFactory(Isatronia::Memory::IFMemory& manager, const CheckerboardDesc&) : IFFactoryBase(manager) {}

		auto publish(Isatronia::Resource::Image image) const
		{
			return memory().create<Isatronia::Resource::Image>(std::move(image));
		}
	};

	void CheckSmokeFrame(Isatronia::Rendering::IRenderingContext& context,
		Isatronia::Rendering::ReadbackRequestResult request, unsigned __int64 frameIndex,
		unsigned __int32 checkX, unsigned __int32 checkY)
	{
		using Isatronia::Rendering::ReadbackRequestResult;
		if (ReadbackRequestResult::Unsupported == request)
		{
			std::fputs("Smoke test checked presentation status only. CPU readback unsupported.\n", stderr);
			return;
		}

		Isatronia::Rendering::ReadbackImage readback;
		if (!context.takeLastReadback(readback) || frameIndex != readback.frameIndex)
		{
			throw std::runtime_error("Smoke-test readback missing or from a different frame.");
		}
		if (checkX >= readback.width || checkY >= readback.height
			|| static_cast<unsigned __int64>(readback.width) * readback.height != readback.rgbaPixels.size() / 4U
			|| 0 != readback.rgbaPixels.size() % 4U)
		{
			throw std::runtime_error("Smoke-test sprite sample lies outside readback bounds.");
		}
		const size_t offset = (static_cast<size_t>(checkY) * readback.width + checkX) * 4U;
		const unsigned __int8 r = readback.rgbaPixels[offset];
		const unsigned __int8 g = readback.rgbaPixels[offset + 1];
		const unsigned __int8 b = readback.rgbaPixels[offset + 2];
		const bool dark = 36 == r && 72 == g && 96 == b;
		const bool light = 140 == r && 196 == g && 220 == b;
		if (dark || light)
		{
			throw std::runtime_error("Smoke-test frame rendered only checkerboard at sprite location.");
		}
	}
}

DemoApp::DemoApp(HINSTANCE _INSTANCE, std::unique_ptr<Isatronia::Rendering::IRenderBackend> _BACKEND)
	: App(_INSTANCE, std::move(_BACKEND))
{
}

DemoApp::~DemoApp()
{
	stopRendering();
	_mSmokeSprite = {};
	_mCheckerboard = {};
}

void DemoApp::setAssetRoot(const std::filesystem::path& _ROOT)
{
	_mAssetRoot = _ROOT;
}

std::filesystem::path DemoApp::resolveAssetRoot() const
{
	if (!_mAssetRoot.empty())
	{
		return _mAssetRoot;
	}
	const std::filesystem::path cwd = std::filesystem::current_path();
	if (std::filesystem::exists(cwd / "rcs"))
	{
		return cwd;
	}
	return cwd.parent_path();
}

void DemoApp::loadSmokeTestAssets()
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

	try
	{
		_mSmokeSprite = factory().create(Isatronia::Sprite::IfspriteSpriteDesc{}).load(spriteConfigPath);
	}
	catch (const std::exception& ex)
	{
		throw std::runtime_error("Invalid smoke-test sprite config '" + spriteConfigPath.string() + "': " + ex.what());
	}

	std::string idleName = "idle";
	auto idleAnimation =
		_mSmokeSprite->getAnimation(idleName);
	if (!idleAnimation)
	{
		throw std::runtime_error("Smoke-test sprite missing 'idle' animation: " + spriteConfigPath.string());
	}

	_mSmokeSprite->setCurrentAnimClip(idleName);
	auto target = _mSmokeSprite->getRenderingTarget();
	if (!target || !target->isLoaded())
	{
		throw std::runtime_error("Smoke-test sprite 'idle' frame is invalid: " + spriteConfigPath.string());
	}

	_mSmokeSpriteWidth = target->getImageInfo().getWidth();
	_mSmokeSpriteHeight = target->getImageInfo().getHeight();
	if (0 >= _mSmokeSpriteWidth || 0 >= _mSmokeSpriteHeight)
	{
		throw std::runtime_error("Smoke-test sprite frame has invalid dimensions: " + spriteConfigPath.string());
	}

	const std::vector<Isatronia::Resource::RGBAInfo>& pixels = target->getImage();
	_mSmokeSampleValid = false;
	for (__int32 y = 0; y < _mSmokeSpriteHeight && !_mSmokeSampleValid; ++y)
	{
		for (__int32 x = 0; x < _mSmokeSpriteWidth; ++x)
		{
			const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(_mSmokeSpriteWidth) + static_cast<size_t>(x);
			if (idx < pixels.size() && 255 == pixels[idx].a)
			{
				const Isatronia::Resource::RGBAInfo& px = pixels[idx];
				const bool matchesDarkChecker = (36 == px.r && 72 == px.g && 96 == px.b);
				const bool matchesLightChecker = (140 == px.r && 196 == px.g && 220 == px.b);
				if (!matchesDarkChecker && !matchesLightChecker)
				{
					_mSmokeSampleX = x;
					_mSmokeSampleY = y;
					_mSmokeSampleValid = true;
					break;
				}
			}
		}
	}

	if (!_mSmokeSampleValid)
	{
		throw std::runtime_error("Smoke-test sprite has no visible non-checkerboard pixels: " + spriteConfigPath.string());
	}
}

void DemoApp::initialize()
{
	if (!mSmokeTest)
	{
		App::initialize();
	}
	if (mSmokeTest)
	{
		loadSmokeTestAssets();
		App::initialize();
	}

	Isatronia::Resource::Image image;
	constexpr __int32 TileSize = 64;
	Isatronia::Resource::ImageInfo info;
	POINT size = { TileSize, TileSize };
	info.setSize(size);
	info.setBitCnt(TileSize * TileSize * 4);
	info.setColorDepth(32);
	info.setRGBA(true);

	std::vector<Isatronia::Resource::RGBAInfo> pixels(static_cast<size_t>(TileSize) * TileSize);
	for ( __int32 y = 0; y < TileSize; ++y )
	{
		for ( __int32 x = 0; x < TileSize; ++x )
		{
			const bool dark = ( ( x / 8 ) + ( y / 8 ) ) % 2 == 0;
			pixels[y * TileSize + x] = dark
				? Isatronia::Resource::RGBAInfo(36, 72, 96)
				: Isatronia::Resource::RGBAInfo(140, 196, 220);
		}
	}

	image.setImage(&info, std::move(pixels));
	image.setLoadState(true);
	_mCheckerboard = factory().create(CheckerboardDesc{}).publish(std::move(image));
}

void DemoApp::update(const Isatronia::Framework::Timer& timer)
{
	using Isatronia::Rendering::ReadbackRequestResult;
	ReadbackRequestResult request = ReadbackRequestResult::Unavailable;
	if (mSmokeTest)
	{
		request = renderingContext().requestNextFrameReadback();
		if (ReadbackRequestResult::Unavailable == request)
		{
			throw std::runtime_error("Smoke-test rendering context unavailable.");
		}
	}

	App::update(timer);
	const Isatronia::Rendering::FrameTimingRecord timing = renderingContext().lastFrameTiming();
	if (Isatronia::Rendering::FramePresentStatus::Succeeded != timing.status)
	{
		throw std::runtime_error("Frame presentation failed with HRESULT " + std::to_string(timing.errorCode));
	}
	if (mSmokeTest)
	{
		CheckSmokeFrame(renderingContext(), request, timing.frameIndex,
			static_cast<unsigned __int32>(16 + _mSmokeSampleX), static_cast<unsigned __int32>(16 + _mSmokeSampleY));
	}
}

void DemoApp::draw(const Isatronia::Framework::Timer& timer)
{
	(void)timer;
	const auto& image = _mCheckerboard;
	if ( image && image->isLoaded() )
	{
		const RECT destination = { 0, 0, mClientWidth, mClientHeight };
		renderingContext().submit({ image, destination, Isatronia::Rendering::ScaleMode::Repeat });
	}

	if (mSmokeTest && _mSmokeSprite)
	{
		auto spriteImage = _mSmokeSprite->getRenderingTarget();
		if (spriteImage && spriteImage->isLoaded())
		{
			const RECT spriteDest = { 16, 16, 16 + _mSmokeSpriteWidth, 16 + _mSmokeSpriteHeight };
			renderingContext().submit({ spriteImage, spriteDest, Isatronia::Rendering::ScaleMode::Fixed });
		}
	}
}
