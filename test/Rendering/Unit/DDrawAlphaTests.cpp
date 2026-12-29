//--------------------------------------------------------------------------------------
// File: DDrawAlphaTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDrawSurface.h"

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

	void DrawRow(DDrawSurface& _VIEW, std::vector<RGBAInfo> _PIXELS)
	{
		ImageInfo info;
		info.setSize({ static_cast<LONG>(_PIXELS.size()), 1 });
		info.setRGBA(true);
		info.setColorDepth(32);
		info.setBitCnt(4);
		Image image;
		image.setImage(&info, std::move(_PIXELS));
		image.setLoadState(true);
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
