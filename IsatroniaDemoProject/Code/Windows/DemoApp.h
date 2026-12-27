//--------------------------------------------------------------------------------------
// File: DemoApp.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Minimal runnable template that can be instantiated with any rendering backend.
//--------------------------------------------------------------------------------------
#pragma once

#include <filesystem>

#include "Isatronia/Platform/App.h"
#include "Isatronia/Rendering/IRenderingContext.h"
#include "Isatronia/Sprite/Sprite.h"

template<typename Backend>
class DemoApp : public Backend
{
public:
	explicit DemoApp(HINSTANCE hInstance) : Backend(hInstance) {}
	~DemoApp() override;

	void setAssetRoot(const std::filesystem::path& assetRoot);

	void initialize() override;
	void update(const Isatronia::Framework::Timer& timer) override;
	void draw(const Isatronia::Framework::Timer& timer) override;

private:
	void loadSmokeTestAssets();
	std::filesystem::path resolveAssetRoot() const;

	size_t mCheckerboardId = 0;
	std::filesystem::path mAssetRoot;
	Isatronia::Sprite::Sprite mSmokeSprite;
	bool mSmokeSpriteLoaded = false;
	bool mSmokeManagersInitialized = false;
	__int32 mSmokeSpriteWidth = 0;
	__int32 mSmokeSpriteHeight = 0;
	bool mSmokeSampleValid = false;
	__int32 mSmokeSampleX = 0;
	__int32 mSmokeSampleY = 0;
};
