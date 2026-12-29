//--------------------------------------------------------------------------------------
// File: CrossfadeBackendTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/D3D12Backend.h"
#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/CrossfadeReference.h"
#include "Support/ScopeExit.h"
#include "Support/SyntheticImageBuilder.h"

#include <array>
#include <bit>
#include <iostream>
#include <memory>
#include <type_traits>
#include <utility>

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::D3D12Backend;
	using Isatronia::Rendering::DDBackend;
	using Isatronia::Rendering::FramePresentStatus;
	using Isatronia::Rendering::ReadbackImage;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderingContext;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::TestSupport::g_crossfadeCases;
	using Isatronia::TestSupport::PopulateSolidImage;
	using Isatronia::TestSupport::ReferenceCrossfade;
	using Isatronia::TestSupport::Rgba8;
	using Isatronia::TestSupport::ScopeExit;

	class CrossfadeDDraw final : public DDBackend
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

	void SetPixelAt(Image& _ROW, DWORD _X, const Rgba8& _COLOR)
	{
		RGBAInfo pixel(_COLOR[0], _COLOR[1], _COLOR[2], _COLOR[3]);
		_ROW.setPixel(_X, 0, pixel);
	}

	void CheckPixel(const ReadbackImage& _FRAME, DWORD _X, DWORD _Y, const Rgba8& _EXPECTED, __int32 _RGB_TOLERANCE)
	{
		const BYTE* const actual = _FRAME.rgbaPixels.data() + (_Y * _FRAME.width + _X) * 4;
		std::cout << "frame=" << _FRAME.frameIndex << " xy=" << _X << ',' << _Y
			<< " expected=" << +_EXPECTED[0] << ',' << +_EXPECTED[1] << ',' << +_EXPECTED[2] << ',' << +_EXPECTED[3]
			<< " actual=" << +actual[0] << ',' << +actual[1] << ',' << +actual[2] << ',' << +actual[3] << '\n';
		for (size_t c = 0; 3 > c; ++c)
		{
			EXPECT_NEAR(_EXPECTED[c], actual[c], _RGB_TOLERANCE) << _X << ',' << _Y << " channel " << c;
		}
		EXPECT_EQ(_EXPECTED[3], actual[3]) << _X << ',' << _Y;
	}

	template<typename Backend>
	void CheckFrames()
	{
		constexpr DWORD count = static_cast<DWORD>(std::size(g_crossfadeCases));
		constexpr DWORD width = 32;
		constexpr DWORD height = 16;
		const HWND window = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, 20, 20,
			width, height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		ASSERT_NE(nullptr, window);
		ScopeExit destroy([window]() { DestroyWindow(window); });
		auto backend = std::make_unique<Backend>();
		Backend& device = *backend;
		RenderingContext context(std::move(backend));
		context.initialize(window, width, height);
		ScopeExit stop([&context]() { context.stop(); });

		Image first, second, third, backgrounds, white, wrongSize, marker;
		for (Image* _ROW : { &first, &second, &backgrounds })
		{
			PopulateSolidImage(*_ROW, count, 1, 0, 0, 0, 0);
		}
		for (DWORD x = 0; count > x; ++x)
		{
			SetPixelAt(first, x, g_crossfadeCases[x].first);
			SetPixelAt(second, x, g_crossfadeCases[x].second);
			SetPixelAt(backgrounds, x, g_crossfadeCases[x].background);
		}
		PopulateSolidImage(third, count, 1, 211, 37, 73, 117);
		PopulateSolidImage(white, count, 1, 255, 255, 255, 255);
		PopulateSolidImage(wrongSize, 1, count, 255, 0, 0, 255);
		PopulateSolidImage(marker, 1, 1, 0, 255, 0, 255);

		unsigned __int64 frame = 0;
		const auto draw = [&](Image& a, Image& b, double progress)
		{
			++frame;
			SCOPED_TRACE(frame);
			context.beginFrame();
			ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
			// Equal pixel count but transposed dimensions. Neither input may cover the marker.
			context.submit({ ObserverPtr<Image>(&marker), {} });
			ASSERT_FALSE(context.submit({ ObserverPtr<Image>(&first), ObserverPtr<Image>(&wrongSize), progress }, {}));
			context.submit({ ObserverPtr<Image>(&backgrounds), { 2, 1, 0, 0 } });
			context.submit({ ObserverPtr<Image>(&white), { 2, 2, 0, 0 } });
			for (LONG y = 1; 3 >= y; ++y)
			{
				ASSERT_TRUE(context.submit({ ObserverPtr<Image>(&a), ObserverPtr<Image>(&b), progress }, { 2, y, 0, 0 }));
			}
			context.present();
			context.endFrame();
			ASSERT_EQ(FramePresentStatus::Succeeded, context.lastFrameTiming().status);
			ASSERT_EQ(frame, context.lastFrameTiming().frameIndex);
			ReadbackImage result;
			ASSERT_TRUE(context.takeLastReadback(result));
			ASSERT_EQ(frame, result.frameIndex);
			ASSERT_EQ(width, result.width);
			ASSERT_EQ(height, result.height);
			ASSERT_EQ(width * height * 4, result.rgbaPixels.size());

			constexpr bool software = std::is_same_v<Backend, CrossfadeDDraw>;
			constexpr __int32 tolerance = software ? 0 : 1;
			std::array<BYTE, 3> rgbMax{ 255, 255, 255 };
			if constexpr (software)
			{
				const DDPIXELFORMAT& format = device.mFormat;
				ASSERT_TRUE(Isatronia::Rendering::DDrawSurface::supports(format));
				const auto maximum = [](DWORD _MASK) { return static_cast<BYTE>((1UL << std::popcount(_MASK)) - 1); };
				rgbMax = { maximum(format.dwRBitMask), maximum(format.dwGBitMask), maximum(format.dwBBitMask) };
				std::cout << "DDraw bits=" << format.dwRGBBitCount << " masks=" << format.dwRBitMask << ','
					<< format.dwGBitMask << ',' << format.dwBBitMask << ',' << format.dwRGBAlphaBitMask;
			}
			else
			{
				static_assert(DXGI_FORMAT_B8G8R8A8_UNORM == Isatronia::Rendering::D3D12Device::BackBufferFormat);
				std::cout << "D3D12 BGRA8_UNORM";
			}
			std::cout << " frame=" << frame << " progress=" << progress << " tolerance="
				<< tolerance << ',' << tolerance << ',' << tolerance << ",0\n";
			CheckPixel(result, 0, 0, { 0, 255, 0, 255 }, 0);
			for (DWORD x = 0; count > x; ++x)
			{
				const RGBAInfo& left = a.getImage()[x];
				const RGBAInfo& right = b.getImage()[x];
				const Rgba8 rows[]{ g_crossfadeCases[x].background, { 255, 255, 255, 255 }, { 0, 0, 0, 255 } };
				for (DWORD y = 1; 3 >= y; ++y)
				{
					const Rgba8 expected = ReferenceCrossfade({ left.r, left.g, left.b, left.a },
						{ right.r, right.g, right.b, right.a }, rows[y - 1], progress, rgbMax);
					CheckPixel(result, x + 2, y, expected, tolerance);
				}
			}
			EXPECT_FALSE(context.takeLastReadback(result));
		};

		for (double _P : Isatronia::TestSupport::g_crossfadeProgress)
		{
			ASSERT_NO_FATAL_FAILURE(draw(first, second, _P));
		}
		// Change one input at a time without changing the progress.
		ASSERT_NO_FATAL_FAILURE(draw(first, second, 0.5));
		ASSERT_NO_FATAL_FAILURE(draw(first, third, 0.5));
		ASSERT_NO_FATAL_FAILURE(draw(second, third, 0.5));
		ASSERT_NO_FATAL_FAILURE(draw(second, first, 0.5));
		// For black to white the binary64 value of 0.3 puts red just below
		// 76.5. The DD7 byte must be 76 even if a rounded product gives 76.5.
		for (double _P : { 0.2, 0.3, 0.4, 0.7 })
		{
			ASSERT_NO_FATAL_FAILURE(draw(first, second, _P));
		}
	}
}

TEST(DDrawCrossfade, MatchesReferenceAcrossFramesAndRejectsMismatchedPairs)
{
	CheckFrames<CrossfadeDDraw>();
}

TEST(D3D12Crossfade, MatchesReferenceAcrossFramesAndRejectsMismatchedPairs)
{
	CheckFrames<D3D12Backend>();
}
