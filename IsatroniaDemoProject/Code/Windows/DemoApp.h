//--------------------------------------------------------------------------------------
// File: DemoApp.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "Isatronia/Platform/App.h"
#include "Isatronia/Sprite/Sprite.h"

#include <filesystem>
#include <memory>

class DemoApp final : public Isatronia::Windows::App
{
public:
	DemoApp(HINSTANCE _INSTANCE, std::unique_ptr<Isatronia::Rendering::IRenderBackend> _BACKEND);
	~DemoApp() override;

	void setAssetRoot(const std::filesystem::path& _ROOT);
	void initialize() override;
	void update(const Isatronia::Framework::Timer& timer) override;
	void draw(const Isatronia::Framework::Timer& timer) override;

private:
	void loadSmokeTestAssets();
	std::filesystem::path resolveAssetRoot() const;

	size_t _mCheckerboardId = 0;
	std::filesystem::path _mAssetRoot;
	Isatronia::Sprite::Sprite _mSmokeSprite;
	bool _mSmokeSpriteLoaded = false;
	bool _mImagesInitialized = false;
	bool _mSmokeManagersInitialized = false;
	__int32 _mSmokeSpriteWidth = 0;
	__int32 _mSmokeSpriteHeight = 0;
	bool _mSmokeSampleValid = false;
	__int32 _mSmokeSampleX = 0;
	__int32 _mSmokeSampleY = 0;
};
