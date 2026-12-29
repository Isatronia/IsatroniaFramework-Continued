//--------------------------------------------------------------------------------------
// File: BackendSamplingTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/D3D12Backend.h"
#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/ScopeExit.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::D3D12Backend;
	using Isatronia::Rendering::DDBackend;
	using Isatronia::Rendering::FramePresentStatus;
	using Isatronia::Rendering::ReadbackImage;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderingContext;
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageInfo;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::TestSupport::ScopeExit;

	class SamplingBackend final : public DDBackend
	{
	protected:
		HRESULT lockSurface(DDSURFACEDESC2& _DESC) override
		{
			const HRESULT hr = DDBackend::lockSurface(_DESC);
			if (SUCCEEDED(hr))
			{
				const DDPIXELFORMAT& format = _DESC.ddpfPixelFormat;
				mBits = { std::popcount(format.dwRBitMask), std::popcount(format.dwGBitMask),
					std::popcount(format.dwBBitMask) };
			}
			return hr;
		}

	public:
		std::array<__int32, 3> mBits{};
	};

	double Coordinate(ScaleMode _MODE, LONG _OFFSET, LONG _SIZE, bool _LINEAR)
	{
		if (ScaleMode::Fixed == _MODE)
		{
			return _OFFSET;
		}
		if (ScaleMode::Repeat == _MODE)
		{
			return _OFFSET % 3;
		}
		return _LINEAR ? std::clamp((_OFFSET + 0.5) * 3 / _SIZE - 0.5, 0.0, 2.0)
			: std::floor(_OFFSET * 3.0 / _SIZE);
	}

	// The red and green ramps interpolate independently. Only the center texel adds blue.
	std::array<double, 3> Pattern(double _X, double _Y)
	{
		return { 19 + 100 * _X, 31 + 90 * _Y, 11 + 220 * (1 - std::abs(_X - 1)) * (1 - std::abs(_Y - 1)) };
	}

	void CheckPixels(const ReadbackImage& result, const RECT& dest, ScaleMode mode, bool linear,
		const std::array<__int32, 3>& bits, LONG& maxError)
	{
		const LONG w = ScaleMode::Fixed == mode ? 3 : dest.right - dest.left;
		const LONG h = ScaleMode::Fixed == mode ? 3 : dest.bottom - dest.top;
		for (LONG y = 0; y < static_cast<LONG>(result.height); ++y)
		{
			for (LONG x = 0; x < static_cast<LONG>(result.width); ++x)
			{
				const LONG dx = x - dest.left;
				const LONG dy = y - dest.top;
				const bool inside = 0 <= dx && dx < w && 0 <= dy && dy < h;
				const std::array<double, 3> rgb = inside ? Pattern(Coordinate(mode, dx, w, linear),
					Coordinate(mode, dy, h, linear)) : std::array<double, 3>{};
				const size_t index = (y * result.width + x) * 4;
				for (size_t c = 0; c < 3; ++c)
				{
					const LONG levels = (1L << bits[c]) - 1;
					const LONG expected = std::lround(std::round(rgb[c] * levels / 255) * 255 / levels);
					const LONG error = std::abs(expected - result.rgbaPixels[index + c]);
					maxError = (std::max)(maxError, error);
					ASSERT_LE(error, inside && linear ? 2 : 0)
						<< "x=" << x << " y=" << y << " channel=" << c << " expected=" << expected;
				}
				ASSERT_EQ(255, result.rgbaPixels[index + 3]) << "x=" << x << " y=" << y;
			}
		}
	}

	template<class Backend>
	void CheckSampling(ScaleMode mode)
	{
		constexpr LONG width = 139;
		constexpr LONG height = 135;
		const HWND window = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP,
			0, 0, width, height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		ASSERT_NE(nullptr, window);
		ScopeExit destroy([window]() { DestroyWindow(window); });
		Image image;
		image.setId(1);
		ImageInfo info;
		info.setSize({ 3, 3 });
		info.setRGBA(true);
		info.setColorDepth(32);
		info.setBitCnt(4);
		image.setImage(&info, std::vector<RGBAInfo>{
			RGBAInfo(19, 31, 11), RGBAInfo(119, 31, 11), RGBAInfo(219, 31, 11),
			RGBAInfo(19, 121, 11), RGBAInfo(119, 121, 231), RGBAInfo(219, 121, 11),
			RGBAInfo(19, 211, 11), RGBAInfo(119, 211, 11), RGBAInfo(219, 211, 11) });
		image.setLoadState(true);

		std::unique_ptr<Backend> backend = std::make_unique<Backend>();
		Backend& device = *backend;
		RenderingContext context(std::move(backend));
		context.initialize(window, width, height);
		const bool linear = std::is_same_v<Backend, D3D12Backend> && ScaleMode::Stretch == mode;
		LONG maxError = 0;
		// Full image, clipped origin with a partial final tile, clipped far edges, downscale.
		for (const RECT& _DEST : { RECT{ 1, 1, 6, 6 }, RECT{ -2, -5, 135, 131 },
			RECT{ 137, 134, 143, 141 }, RECT{ 0, 0, 2, 2 } })
		{
			SCOPED_TRACE(testing::Message() << _DEST.left << "," << _DEST.top);
			ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
			context.beginFrame();
			context.submit({ ObserverPtr<Image>(&image), _DEST, mode });
			context.present();
			context.endFrame();
			ASSERT_EQ(FramePresentStatus::Succeeded, context.lastFrameTiming().status);
			ReadbackImage result;
			ASSERT_TRUE(context.takeLastReadback(result));
			ASSERT_EQ(context.lastFrameTiming().frameIndex, result.frameIndex);
			ASSERT_EQ(width, result.width);
			ASSERT_EQ(height, result.height);
			ASSERT_EQ(width * height * 4, result.rgbaPixels.size());

			std::array<__int32, 3> bits{ 8, 8, 8 };
			if constexpr (std::is_same_v<Backend, SamplingBackend>)
			{
				bits = device.mBits;
				ASSERT_TRUE(5 <= bits[0] && 5 <= bits[1] && 5 <= bits[2]);
			}
			ASSERT_NO_FATAL_FAILURE(CheckPixels(result, _DEST, mode, linear, bits, maxError));
		}
		testing::Test::RecordProperty("maxRgbError", maxError);
	}
}

TEST(DDrawSampling, FixedUsesNativeSizeAndClips)
{
	CheckSampling<SamplingBackend>(ScaleMode::Fixed);
}

TEST(D3D12Sampling, FixedUsesNativeSizeAndClips)
{
	CheckSampling<D3D12Backend>(ScaleMode::Fixed);
}

TEST(DDrawSampling, RepeatClipsPartialTiles)
{
	CheckSampling<SamplingBackend>(ScaleMode::Repeat);
}

TEST(D3D12Sampling, RepeatClipsPartialTiles)
{
	CheckSampling<D3D12Backend>(ScaleMode::Repeat);
}

TEST(DDrawSampling, StretchFloorsFromUnclippedOrigin)
{
	CheckSampling<SamplingBackend>(ScaleMode::Stretch);
}

TEST(D3D12Sampling, StretchClampsLinearSamplesAtTexelCenters)
{
	CheckSampling<D3D12Backend>(ScaleMode::Stretch);
}
