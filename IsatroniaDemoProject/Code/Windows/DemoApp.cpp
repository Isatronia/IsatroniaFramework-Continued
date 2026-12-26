//--------------------------------------------------------------------------------------
// File: DemoApp.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "DemoApp.h"

#include "Isatronia/Platform/DDApp.h"
#include "Isatronia/Platform/D2DApp.h"
#include "Isatronia/Platform/D3D12App.h"
#include "Isatronia/Resource/Image.h"
#include "Isatronia/Resource/ImageInfo.h"
#include "Isatronia/Resource/RGBInfo.h"

template<typename Backend>
void DemoApp<Backend>::initialize()
{
	Backend::initialize();

	Isatronia::Resource::ImageManager::initialize();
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
	this->mRenderingContext->beginFrame();
	draw(timer);
	this->mRenderingContext->present();
	this->mRenderingContext->endFrame();
}

template<typename Backend>
void DemoApp<Backend>::draw(const Isatronia::Framework::Timer& timer)
{
	auto image = Isatronia::Resource::ImageManager::get(mCheckerboardId);
	if ( !image.isValid() || !image->isLoaded() )
	{
		return;
	}

	const RECT destination = { 0, 0, this->mClientWidth, this->mClientHeight };
	this->mRenderingContext->submit({ image, destination, Isatronia::Rendering::ScaleMode::Repeat });
}

template class DemoApp<Isatronia::Windows::DDApp>;
template class DemoApp<Isatronia::Windows::D2DApp>;
template class DemoApp<Isatronia::Windows::D3D12App>;
