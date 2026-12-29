//--------------------------------------------------------------------------------------
// File: DDrawBlendTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/CrossfadeReference.h"
#include "Support/ScopeExit.h"
#include "Support/SyntheticImageBuilder.h"

#include <bit>
#include <cmath>
#include <iostream>
#include <memory>
#include <utility>

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::DDBackend;
	using Isatronia::Rendering::FramePresentStatus;
	using Isatronia::Rendering::ReadbackImage;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderingContext;
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::TestSupport::PopulateSolidImage;
	using Isatronia::TestSupport::ScopeExit;

	class BlendBackend final : public DDBackend
	{
	protected:
		HRESULT lockSurface(DDSURFACEDESC2& _DESC) override
		{
			const HRESULT hr = DDBackend::lockSurface(_DESC);
			if (SUCCEEDED(hr))
			{
				mFormat = _DESC.ddpfPixelFormat;
			}
			return hr;
		}

	public:
		DDPIXELFORMAT mFormat{};
	};

	// Either one half-opacity draw, or its stored result under another half-opacity layer.
	BYTE Channel(DWORD _MASK, BYTE _FIRST, bool _FADE = false)
	{
		const DWORD maximum = (1UL << std::popcount(_MASK)) - 1;
		const double first = std::round(_FIRST * maximum / 255.0);
		const double stored = _FADE ? std::round(first * 127 / 255) : first;
		return static_cast<BYTE>(std::lround(stored * 255 / maximum));
	}
}

TEST(DDrawBlend, CompositesOverlappingCommandsInSubmissionOrder)
{
	HWND window = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP,
		40, 50, 8, 130, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	ASSERT_NE(nullptr, window);
	ScopeExit destroy([window]() { DestroyWindow(window); });
	auto backend = std::make_unique<BlendBackend>();
	BlendBackend& device = *backend;
	RenderingContext context(std::move(backend));
	context.initialize(window, 8, 130);
	ScopeExit stop([&context]() { context.stop(); });

	Image blue, red, transparent, halfRed, green, halfGreen, halfWhite;
	PopulateSolidImage(blue, 1, 1, 0, 0, 255, 255);
	PopulateSolidImage(red, 1, 1, 255, 0, 0, 255);
	PopulateSolidImage(transparent, 1, 1, 255, 0, 0, 0);
	PopulateSolidImage(halfRed, 1, 1, 255, 0, 0, 128);
	PopulateSolidImage(green, 1, 1, 0, 255, 0, 255);
	PopulateSolidImage(halfGreen, 1, 1, 0, 255, 0, 128);
	PopulateSolidImage(halfWhite, 1, 1, 255, 255, 255, 128);
	const auto draw = [&](Image& _IMAGE, LONG _LEFT, LONG _RIGHT)
	{
		context.submit({ ObserverPtr<Image>(&_IMAGE), { _LEFT, 0, _RIGHT, 130 }, ScaleMode::Repeat });
	};

	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	context.beginFrame();
	draw(blue, 0, 7);
	draw(red, 0, 1);
	draw(transparent, 1, 2);
	draw(halfRed, 2, 4);
	draw(halfGreen, 3, 6);
	draw(halfRed, 5, 6);
	draw(green, 6, 7);
	draw(halfWhite, 7, 8);
	context.present();
	context.endFrame();
	ASSERT_EQ(FramePresentStatus::Succeeded, context.lastFrameTiming().status);
	ReadbackImage result;
	ASSERT_TRUE(context.takeLastReadback(result));
	ASSERT_EQ(8U, result.width);
	ASSERT_EQ(130U, result.height);
	ASSERT_EQ(8U * 130 * 4, result.rgbaPixels.size());

	const DWORD r = device.mFormat.dwRBitMask;
	const DWORD g = device.mFormat.dwGBitMask;
	const DWORD b = device.mFormat.dwBBitMask;
	const BYTE row[] = {
		255, 0, 0, 255,  0, 0, 255, 255,
		Channel(r, 128), 0, Channel(b, 127), 255,
		Channel(r, 128, true), Channel(g, 128), Channel(b, 127, true), 255,
		0, Channel(g, 128), Channel(b, 127), 255,
		Channel(r, 128), Channel(g, 128, true), Channel(b, 127, true), 255,
		0, 255, 0, 255,  Channel(r, 128), Channel(g, 128), Channel(b, 128), 255
	};
	for (size_t i = 0; i < result.rgbaPixels.size(); ++i)
	{
		ASSERT_EQ(row[i % sizeof(row)], result.rgbaPixels[i]) << "byte " << i;
	}
}

TEST(DDrawBlend, CrossfadeClipsBothInputsAcrossTilesInSubmissionOrder)
{
	using Isatronia::TestSupport::ReferenceCrossfade;
	using Isatronia::TestSupport::Rgba8;
	const HWND window = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP,
		40, 50, 4, 130, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	ASSERT_NE(nullptr, window);
	ScopeExit destroy([window]() { DestroyWindow(window); });
	auto backend = std::make_unique<BlendBackend>();
	BlendBackend& device = *backend;
	RenderingContext context(std::move(backend));
	context.initialize(window, 4, 130);
	ScopeExit stop([&context]() { context.stop(); });

	Image background, first, second, marker;
	PopulateSolidImage(background, 1, 1, 0, 255, 0, 255);
	PopulateSolidImage(first, 3, 132, 0, 0, 0, 0);
	PopulateSolidImage(second, 3, 132, 0, 0, 0, 0);
	PopulateSolidImage(marker, 1, 1, 255, 255, 255, 255);
	for (DWORD y = 0; 132 > y; ++y)
	{
		for (DWORD x = 0; 3 > x; ++x)
		{
			RGBAInfo a(static_cast<BYTE>(y), static_cast<BYTE>(80 * x), 0, 128);
			RGBAInfo b(0, static_cast<BYTE>(y), static_cast<BYTE>(100 * x), 255);
			first.setPixel(x, y, a);
			second.setPixel(x, y, b);
		}
	}

	context.beginFrame();
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	context.submit({ ObserverPtr<Image>(&background), { 0, 0, 4, 130 }, ScaleMode::Repeat });
	ASSERT_TRUE(context.submit({ ObserverPtr<Image>(&first), ObserverPtr<Image>(&second), 0.25 }, { -1, -1, 0, 0 }));
	context.submit({ ObserverPtr<Image>(&marker), { 1, 64, 2, 65 } });
	context.present();
	context.endFrame();
	ASSERT_EQ(FramePresentStatus::Succeeded, context.lastFrameTiming().status);
	ReadbackImage result;
	ASSERT_TRUE(context.takeLastReadback(result));
	ASSERT_EQ(1ULL, result.frameIndex);
	ASSERT_EQ(4U, result.width);
	ASSERT_EQ(130U, result.height);
	ASSERT_EQ(4U * 130 * 4, result.rgbaPixels.size());

	const DDPIXELFORMAT& format = device.mFormat;
	const auto maximum = [](DWORD _MASK) { return static_cast<BYTE>((1UL << std::popcount(_MASK)) - 1); };
	const std::array<BYTE, 3> rgbMax{ maximum(format.dwRBitMask), maximum(format.dwGBitMask), maximum(format.dwBBitMask) };
	std::cout << "DDraw frame=" << result.frameIndex << " bits=" << format.dwRGBBitCount
		<< " masks=" << format.dwRBitMask << ',' << format.dwGBitMask << ',' << format.dwBBitMask
		<< ',' << format.dwRGBAlphaBitMask << " tolerance=0,0,0,0\n";
	constexpr Rgba8 green{ 0, 255, 0, 255 };
	for (size_t y = 0; 130 > y; ++y)
	{
		for (size_t x = 0; 4 > x; ++x)
		{
			Rgba8 expected = green;
			if (1 == x && 64 == y)
			{
				expected = { 255, 255, 255, 255 };
			}
			else if (2 > x)
			{
				const size_t index = (y + 1) * 3 + x + 1;
				const RGBAInfo& a = first.getImage()[index];
				const RGBAInfo& b = second.getImage()[index];
				expected = ReferenceCrossfade({ a.r, a.g, a.b, a.a }, { b.r, b.g, b.b, b.a }, green, 0.25, rgbMax);
			}
			for (size_t c = 0; 4 > c; ++c)
			{
				ASSERT_EQ(expected[c], result.rgbaPixels[(y * 4 + x) * 4 + c]) << x << ',' << y << " channel " << c;
			}
		}
	}
}
