//--------------------------------------------------------------------------------------
// File: DDrawBlendTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/ScopeExit.h"
#include "Support/SyntheticImageBuilder.h"

#include <bit>
#include <cmath>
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
