//--------------------------------------------------------------------------------------
// File: DDrawAlphaTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDrawSurface.h"
#include "Support/CrossfadeReference.h"

#include <bit>
#include <cmath>
#include <utility>
#include <vector>

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::DDrawSurface;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageInfo;
	using Isatronia::Resource::RGBAInfo;

	DDSURFACEDESC2 Row(void* _DATA, DWORD _WIDTH, DWORD _BITS, DWORD _R, DWORD _G, DWORD _B, DWORD _A = 0)
	{
		DDSURFACEDESC2 desc{};
		desc.dwSize = sizeof(desc);
		desc.dwWidth = _WIDTH;
		desc.dwHeight = 1;
		desc.lPitch = _WIDTH * (_BITS / 8);
		desc.lpSurface = _DATA;
		DDPIXELFORMAT& format = desc.ddpfPixelFormat;
		format.dwSize = sizeof(format);
		format.dwFlags = DDPF_RGB | (0 == _A ? 0 : DDPF_ALPHAPIXELS);
		format.dwRGBBitCount = _BITS;
		format.dwRBitMask = _R;
		format.dwGBitMask = _G;
		format.dwBBitMask = _B;
		format.dwRGBAlphaBitMask = _A;
		return desc;
	}

	void SetRow(Image& _IMAGE, std::vector<RGBAInfo> _PIXELS)
	{
		ImageInfo info;
		info.setSize({ static_cast<LONG>(_PIXELS.size()), 1 });
		info.setRGBA(true);
		info.setColorDepth(32);
		info.setBitCnt(4);
		_IMAGE.setImage(&info, std::move(_PIXELS));
		_IMAGE.setLoadState(true);
	}

	void DrawRow(DDrawSurface& _VIEW, std::vector<RGBAInfo> _PIXELS)
	{
		Image image;
		SetRow(image, std::move(_PIXELS));
		_VIEW.draw({ ObserverPtr<Image>(&image), {} });
	}

	// Keep normalized channels at their stored precision between commands.
	struct Reference
	{
		double r = 0;
		double g = 0;
		double b = 0;
		double a = 1;
	};

	void Composite(Reference& dest, const RGBAInfo& source, const DDPIXELFORMAT& format)
	{
		if (0 == source.a)
		{
			return;
		}
		const double opacity = source.a / 255.0;
		const double remaining = dest.a * (1 - opacity);
		const double alpha = opacity + remaining;
		const auto channel = [&](BYTE _S, double _D, DWORD _MASK)
		{
			const double value = ((_S / 255.0) * opacity + _D * remaining) / alpha;
			const DWORD maximum = (1UL << std::popcount(_MASK)) - 1;
			return std::round(value * maximum) / maximum;
		};
		dest.r = channel(source.r, dest.r, format.dwRBitMask);
		dest.g = channel(source.g, dest.g, format.dwGBitMask);
		dest.b = channel(source.b, dest.b, format.dwBBitMask);
		dest.a = std::round(alpha * 255) / 255;
	}
}

TEST(DDrawAlpha, QuantizesEachLayerBeforeBlendingTheNext)
{
	std::vector<BYTE> buffer(256 * 4 + 2, 0xcd);
	BYTE* const data = buffer.data() + 1;
	for (const DDSURFACEDESC2& _DESC : {
		Row(data, 256, 16, 0x7c00, 0x03e0, 0x001f), Row(data, 256, 16, 0xf800, 0x07e0, 0x001f),
		Row(data, 256, 24, 0xff, 0xff0000, 0xff00), Row(data, 256, 32, 0xff0000, 0xff00, 0xff),
		Row(data, 256, 32, 0xff000000, 0xff00, 0xff0000, 0xff) })
	{
		SCOPED_TRACE(_DESC.ddpfPixelFormat.dwRBitMask);
		auto view = DDrawSurface::fromLock(_DESC, { 0, 0, 256, 1 });
		ASSERT_TRUE(view);
		view->clear();
		std::vector<Reference> expected(256);
		if (0 != _DESC.ddpfPixelFormat.dwRGBAlphaBitMask)
		{
			for (LONG x = 0; x < 256; ++x)
			{
				const BYTE alpha = static_cast<BYTE>(91 * x + 3);
				view->writePixel(x, 0, RGBAInfo(0, 0, 0, alpha));
				expected[x].a = alpha / 255.0;
			}
		}
		for (LONG layer = 0; layer < 4; ++layer)
		{
			SCOPED_TRACE(layer);
			std::vector<RGBAInfo> pixels;
			std::vector<BYTE> rgba;
			for (LONG x = 0; x < 256; ++x)
			{
				pixels.emplace_back(static_cast<BYTE>(17 * x + layer), static_cast<BYTE>(31 * layer - x),
					static_cast<BYTE>(x + 79 * layer), static_cast<BYTE>(x + 53 * layer));
				Reference& dest = expected[x];
				Composite(dest, pixels.back(), _DESC.ddpfPixelFormat);
				for (double _VALUE : { dest.r, dest.g, dest.b, dest.a })
				{
					rgba.push_back(static_cast<BYTE>(std::lround(_VALUE * 255)));
				}
			}
			DrawRow(*view, std::move(pixels));
			const auto capture = view->capture();
			ASSERT_TRUE(capture);
			ASSERT_EQ(rgba, capture->rgbaPixels);
			EXPECT_EQ(0xcd, buffer.front());
			EXPECT_EQ(0xcd, data[_DESC.lPitch]);
		}
	}
}

TEST(DDrawAlpha, NormalizesStraightColorsByUnroundedOutputAlpha)
{
	DWORD pixels[]{ 0x800000ff, 0x00123456, 0x02000000, 0x00abcdef };
	const DDSURFACEDESC2 desc = Row(pixels, 4, 32, 0xff0000, 0xff00, 0xff, 0xff000000);
	auto view = DDrawSurface::fromLock(desc, { 0, 0, 4, 1 });
	ASSERT_TRUE(view);
	DrawRow(*view, { RGBAInfo(255, 0, 0, 128), RGBAInfo(0, 255, 0, 128),
		RGBAInfo(254, 0, 0, 2), RGBAInfo(11, 22, 33, 0) });
	EXPECT_EQ(0xc0aa0055UL, pixels[0]);
	EXPECT_EQ(0x8000ff00UL, pixels[1]);
	EXPECT_EQ(0x04800000UL, pixels[2]); // Red is exactly 127.5 before rounding.
	EXPECT_EQ(0x00abcdefUL, pixels[3]);
}

TEST(DDrawAlpha, TransparentSourcePreservesUnusedBits)
{
	DWORD pixel = 0x734080ff;
	const DDSURFACEDESC2 desc = Row(&pixel, 1, 32, 0xff0000, 0xff00, 0xff);
	auto view = DDrawSurface::fromLock(desc, { 0, 0, 1, 1 });
	ASSERT_TRUE(view);
	DrawRow(*view, { RGBAInfo(211, 12, 19, 0) });
	EXPECT_EQ(0x734080ffUL, pixel);
}

TEST(DDrawAlpha, CrossfadeKeepsHalfUnitsAndTransparentDestinations)
{
	DWORD pixels[]{ 0xffffffff, 0x33000000, 0xff000000, 0x800000ff, 0x00123456, 0xff00ff00 };
	const DDSURFACEDESC2 desc = Row(pixels, 6, 32, 0xff0000, 0xff00, 0xff, 0xff000000);
	auto view = DDrawSurface::fromLock(desc, { 0, 0, 6, 1 });
	ASSERT_TRUE(view);
	Image first, second;
	const RGBAInfo transparent(0, 0, 255, 0);
	const RGBAInfo red(255, 0, 0);
	SetRow(first, { transparent, transparent, transparent, transparent, transparent, red });
	SetRow(second, { red, RGBAInfo(21, 0, 0, 51), RGBAInfo(85, 0, 0, 147), red, RGBAInfo(0, 255, 0, 0), RGBAInfo(0, 0, 255) });
	view->draw({ ObserverPtr<Image>(&first), ObserverPtr<Image>(&second), 0.5 }, {});
	EXPECT_EQ(0xffff8080UL, pixels[0]); // Rounding the mixed alpha early produces 127 instead of 128.
	EXPECT_EQ(0x47080000UL, pixels[1]); // Red is 7.5 over translucent black.
	EXPECT_EQ(0xff190000UL, pixels[2]); // Red is 24.5 over opaque black.
	EXPECT_EQ(0xc0aa0055UL, pixels[3]);
	EXPECT_EQ(0x00123456UL, pixels[4]);
	EXPECT_EQ(0xff800080UL, pixels[5]); // Two opaque inputs fully cover green.
}

TEST(DDrawAlpha, CrossfadeRoundsExactHalvesUpForEveryProgress)
{
	DWORD pixels[3]{};
	const DDSURFACEDESC2 desc = Row(pixels, 3, 32, 0xff0000, 0xff00, 0xff, 0xff000000);
	auto view = DDrawSurface::fromLock(desc, { 0, 0, 3, 1 });
	ASSERT_TRUE(view);
	Image first, second;
	SetRow(first, { RGBAInfo(138, 0, 0, 64), RGBAInfo(0, 191, 0, 170), RGBAInfo(0, 0, 3, 210) });
	SetRow(second, { RGBAInfo(53, 0, 0, 192), RGBAInfo(0, 128, 0, 254), RGBAInfo(0, 0, 24, 238) });

	// Both endpoints give the same straight channel over each background:
	// red 42.5, green 127.5 and blue 34.5. Check stored bytes without the oracle.
	for (double _P : { 0.0, 0.1, 0.2, 0.3, 1.0 / 3.0, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0 })
	{
		SCOPED_TRACE(_P);
		pixels[0] = 0xc0000000;
		pixels[1] = 0xfe000000;
		pixels[2] = 0xaa0000ff;
		view->draw({ ObserverPtr<Image>(&first), ObserverPtr<Image>(&second), _P }, {});
		EXPECT_EQ(43UL, (pixels[0] >> 16) & 255);
		EXPECT_EQ(128UL, (pixels[1] >> 8) & 255);
		EXPECT_EQ(35UL, pixels[2] & 255);
	}
}

TEST(DDrawAlpha, CrossfadeSeparatesAdjacentProgressValuesAtAHalf)
{
	DWORD pixels[2]{};
	const DDSURFACEDESC2 desc = Row(pixels, 2, 32, 0xff0000, 0xff00, 0xff, 0xff000000);
	auto view = DDrawSurface::fromLock(desc, { 0, 0, 2, 1 });
	ASSERT_TRUE(view);
	Image first, second;
	SetRow(first, { RGBAInfo(42, 43, 0), RGBAInfo(0, 0, 0, 50) });
	SetRow(second, { RGBAInfo(44, 41, 0), RGBAInfo(0, 0, 0, 52) });
	const auto check = [&](double _T, DWORD _COLOR, DWORD _OPACITY)
	{
		pixels[0] = pixels[1] = 0;
		view->draw({ ObserverPtr<Image>(&first), ObserverPtr<Image>(&second), _T }, {});
		EXPECT_EQ(_COLOR, pixels[0]);
		EXPECT_EQ(_OPACITY, pixels[1]);
	};
	check(std::nextafter(0.25, 0.0), 0xff2a2b00, 0x32000000);
	check(0.25, 0xff2b2b00, 0x33000000);
	check(std::nextafter(0.25, 1.0), 0xff2b2a00, 0x33000000);
}

TEST(DDrawAlpha, CrossfadeMatchesAllSourceAlphaPairsAtNativePrecision)
{
	using Isatronia::TestSupport::ReferenceCrossfade;
	using Isatronia::TestSupport::Rgba8;
	constexpr LONG width = 256 * 256;
	std::vector<RGBAInfo> a, b;
	a.reserve(width);
	b.reserve(width);
	for (LONG x = 0; width > x; ++x)
	{
		const BYTE i = static_cast<BYTE>(x / 256);
		const BYTE j = static_cast<BYTE>(x % 256);
		a.emplace_back(i, j, 255, i);
		b.emplace_back(j, 0, i, j);
	}
	Image first, second;
	SetRow(first, std::move(a));
	SetRow(second, std::move(b));
	std::vector<BYTE> buffer(width * 4);
	BYTE* const data = buffer.data();
	for (const DDSURFACEDESC2& _DESC : {
		Row(data, width, 16, 0x7c00, 0x03e0, 0x001f), Row(data, width, 16, 0xf800, 0x07e0, 0x001f),
		Row(data, width, 24, 0xff, 0xff0000, 0xff00), Row(data, width, 32, 0xff0000, 0xff00, 0xff),
		Row(data, width, 32, 0xff000000, 0xff00, 0xff0000, 0xff) })
	{
		const DDPIXELFORMAT& format = _DESC.ddpfPixelFormat;
		SCOPED_TRACE(format.dwRBitMask);
		const auto maximum = [](DWORD _MASK) { return static_cast<BYTE>((1UL << std::popcount(_MASK)) - 1); };
		const std::array<BYTE, 3> rgbMax{ maximum(format.dwRBitMask), maximum(format.dwGBitMask), maximum(format.dwBBitMask) };
		auto view = DDrawSurface::fromLock(_DESC, { 0, 0, width, 1 });
		ASSERT_TRUE(view);
		for (double _P : Isatronia::TestSupport::g_crossfadeProgress)
		{
			SCOPED_TRACE(_P);
			std::vector<BYTE> expected;
			expected.reserve(width * 4);
			for (LONG x = 0; width > x; ++x)
			{
				const BYTE alpha = 0 == format.dwRGBAlphaBitMask ? 255 : static_cast<BYTE>(x * 91 + 3);
				view->writePixel(x, 0, RGBAInfo(19, 83, 227, alpha));
				const RGBAInfo& left = first.getImage()[x];
				const RGBAInfo& right = second.getImage()[x];
				const Rgba8 pixel = ReferenceCrossfade({ left.r, left.g, left.b, left.a },
					{ right.r, right.g, right.b, right.a }, { 19, 83, 227, alpha }, _P, rgbMax);
				expected.insert(expected.end(), pixel.begin(), pixel.end());
			}
			view->draw({ ObserverPtr<Image>(&first), ObserverPtr<Image>(&second), _P }, {});
			const auto capture = view->capture();
			ASSERT_TRUE(capture);
			ASSERT_EQ(expected, capture->rgbaPixels);
		}
	}
}
