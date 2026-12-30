//--------------------------------------------------------------------------------------
// File: DDrawSurfaceTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDrawSurface.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace
{
	using Isatronia::Rendering::ImageInput;
	using Isatronia::Rendering::DDrawSurface;
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageInfo;
	using Isatronia::Resource::RGBAInfo;

	constexpr LONG g_low = (std::numeric_limits<LONG>::min)();
	constexpr LONG g_high = (std::numeric_limits<LONG>::max)();

	DDPIXELFORMAT Format(DWORD _BITS, DWORD _R, DWORD _G, DWORD _B, DWORD _A = 0)
	{
		DDPIXELFORMAT result{};
		result.dwSize = sizeof(result);
		result.dwFlags = DDPF_RGB | (0 == _A ? 0 : DDPF_ALPHAPIXELS);
		result.dwRGBBitCount = _BITS;
		result.dwRBitMask = _R;
		result.dwGBitMask = _G;
		result.dwBBitMask = _B;
		result.dwRGBAlphaBitMask = _A;
		return result;
	}

	struct Layout
	{
		DDPIXELFORMAT format;
		LONG bytes;
		DWORD redMax;
		DWORD greenMax;
		bool alpha;
	};

	const Layout g_argb{ Format(32, 0xff0000, 0xff00, 0xff, 0xff000000), 4, 255, 255, true };
	const Layout g_layouts[] = {
		{ Format(15, 0x7c00, 0x03e0, 0x001f), 2, 31, 31, false },
		{ Format(16, 0x7c00, 0x03e0, 0x001f), 2, 31, 31, false },
		{ Format(16, 0xf800, 0x07e0, 0x001f), 2, 31, 63, false },
		{ Format(24, 0xff0000, 0xff00, 0xff), 3, 255, 255, false },
		{ Format(32, 0xff0000, 0xff00, 0xff), 4, 255, 255, false },
		g_argb
	};

	DWORD Quantize(BYTE _VALUE, DWORD _MAX)
	{
		return static_cast<DWORD>(std::lround(_VALUE * (_MAX / 255.0)));
	}

	BYTE Expand(DWORD _STORED, DWORD _MAX)
	{
		return static_cast<BYTE>(std::lround(_STORED * (255.0 / _MAX)));
	}

	constexpr size_t g_guard = 13; // Deliberately misalign the first pixel.

	// Build the expected byte stream independently, without decoding the descriptor's masks.
	class PaddedSurface
	{
	public:
		PaddedSurface(const Layout& _LAYOUT, LONG _WIDTH, LONG _HEIGHT, LONG _PITCH)
			: mBounds{ 0, 0, _WIDTH, _HEIGHT }, mStorage(2 * g_guard + std::abs(_PITCH) * _HEIGHT, 0xcd),
			  mExpected(mStorage), mRgba(static_cast<size_t>(_WIDTH) * _HEIGHT * 4), _mLayout(_LAYOUT)
		{
			mDesc.dwSize = sizeof(mDesc);
			mDesc.dwWidth = _WIDTH;
			mDesc.dwHeight = _HEIGHT;
			mDesc.lPitch = _PITCH;
			mDesc.ddpfPixelFormat = _LAYOUT.format;
			mDesc.lpSurface = mStorage.data() + offset(0, 0);
		}

		void expectPixel(LONG x, LONG y, const RGBAInfo& color)
		{
			const DWORD r = Quantize(color.r, _mLayout.redMax);
			const DWORD g = Quantize(color.g, _mLayout.greenMax);
			const DWORD b = Quantize(color.b, _mLayout.redMax);
			const BYTE a = _mLayout.alpha ? color.a : 255;
			const DWORD pixel = 2 == _mLayout.bytes ? (r * (_mLayout.greenMax + 1) + g) * 32 + b
				: (r << 16) | (g << 8) | b | (_mLayout.alpha ? static_cast<DWORD>(a) << 24 : 0);
			const size_t index = offset(x, y);
			for (LONG i = 0; i < _mLayout.bytes; ++i)
			{
				mExpected[index + i] = static_cast<BYTE>(pixel >> (8 * i));
			}
			const size_t out = (static_cast<size_t>(y) * mBounds.right + x) * 4;
			mRgba[out] = Expand(r, _mLayout.redMax);
			mRgba[out + 1] = Expand(g, _mLayout.greenMax);
			mRgba[out + 2] = Expand(b, _mLayout.redMax);
			mRgba[out + 3] = a;
		}

		void expectBlack()
		{
			for (LONG y = 0; y < mBounds.bottom; ++y)
			{
				for (LONG x = 0; x < mBounds.right; ++x)
				{
					expectPixel(x, y, RGBAInfo(0, 0, 0));
				}
			}
		}

		void check(const DDrawSurface& _VIEW) const
		{
			EXPECT_EQ(mExpected, mStorage);
			const auto image = _VIEW.capture();
			ASSERT_TRUE(image);
			EXPECT_EQ(mDesc.dwWidth, image->width);
			EXPECT_EQ(mDesc.dwHeight, image->height);
			EXPECT_EQ(mRgba, image->rgbaPixels);
			EXPECT_EQ(mExpected, mStorage);
		}

	private:
		size_t offset(LONG _X, LONG _Y) const
		{
			const LONG line = 0 < mDesc.lPitch ? _Y : mBounds.bottom - 1 - _Y;
			return g_guard + line * std::abs(mDesc.lPitch) + _X * _mLayout.bytes;
		}

	public:
		RECT mBounds;
		DDSURFACEDESC2 mDesc{};
		std::vector<BYTE> mStorage;
		std::vector<BYTE> mExpected;
		std::vector<BYTE> mRgba;

	private:
		Layout _mLayout;
	};

	Image MakeImage(LONG _WIDTH, LONG _HEIGHT, std::vector<RGBAInfo> _PIXELS)
	{
		ImageInfo info;
		info.setSize({ _WIDTH, _HEIGHT });
		info.setRGBA(true);
		info.setColorDepth(32);
		info.setBitCnt(4);
		Image image;
		image.setImage(&info, std::move(_PIXELS));
		image.setLoadState(true);
		return image;
	}
}

TEST(DDrawSurface, QuantizesAllChannelValuesAndPreservesPadding)
{
	for (const Layout& _LAYOUT : g_layouts)
	{
		SCOPED_TRACE(_LAYOUT.format.dwRBitMask);
		const LONG stride = 256 * _LAYOUT.bytes + 7;
		for (LONG _PITCH : { stride, -stride })
		{
			SCOPED_TRACE(_PITCH);
			PaddedSurface buffer(_LAYOUT, 256, 2, _PITCH);
			auto view = DDrawSurface::fromLock(buffer.mDesc, buffer.mBounds);
			ASSERT_TRUE(view);
			for (LONG x = 0; x < 256; ++x)
			{
				const BYTE value = static_cast<BYTE>(x);
				const RGBAInfo gray(value, value, value);
				const RGBAInfo mixed(value, static_cast<BYTE>(255 - value), static_cast<BYTE>(x * 37), value);
				view->writePixel(x, 0, gray);
				view->writePixel(x, 1, mixed);
				buffer.expectPixel(x, 0, gray);
				buffer.expectPixel(x, 1, mixed);
			}
			buffer.check(*view);
			for (LONG x = 0; x < 256; ++x)
			{
				EXPECT_LE(std::abs(buffer.mRgba[x * 4] - x), 31 == _LAYOUT.redMax ? 4 : 0);
				EXPECT_LE(std::abs(buffer.mRgba[x * 4 + 1] - x), 31 == _LAYOUT.greenMax ? 4 : 63 == _LAYOUT.greenMax ? 2 : 0);
				EXPECT_LE(std::abs(buffer.mRgba[x * 4 + 2] - x), 31 == _LAYOUT.redMax ? 4 : 0);
			}
		}
	}
}

TEST(DDrawSurface, WritesOnlyAddressedBytesAndClearsToOpaqueBlack)
{
	const RGBAInfo colors[] = { RGBAInfo(255, 0, 0), RGBAInfo(0, 255, 0), RGBAInfo(0, 0, 255) };
	for (const Layout& _LAYOUT : g_layouts)
	{
		for (LONG _PITCH : { 17, -17 })
		{
			SCOPED_TRACE(_PITCH);
			PaddedSurface buffer(_LAYOUT, 3, 2, _PITCH);
			auto view = DDrawSurface::fromLock(buffer.mDesc, buffer.mBounds);
			ASSERT_TRUE(view);
			view->writePixel(-1, 0, colors[0]);
			view->writePixel(0, -1, colors[0]);
			view->writePixel(3, 0, colors[0]);
			view->writePixel(0, 2, colors[0]);
			view->writePixel(g_low, g_high, colors[0]);
			EXPECT_EQ(buffer.mExpected, buffer.mStorage);
			for (LONG x = 0; x < 3; ++x)
			{
				view->writePixel(x, 0, colors[x]);
				buffer.expectPixel(x, 0, colors[x]);
				EXPECT_EQ(buffer.mExpected, buffer.mStorage);
				view->writePixel(x, 1, colors[2 - x]);
				buffer.expectPixel(x, 1, colors[2 - x]);
				EXPECT_EQ(buffer.mExpected, buffer.mStorage);
			}
			buffer.check(*view);
			view->clear();
			buffer.expectBlack();
			buffer.check(*view);
		}
	}
}

TEST(DDrawSurface, HonorsChannelOrderAndIgnoresUnusedBits)
{
	DWORD pixel = 0;
	DDSURFACEDESC2 desc{};
	desc.dwSize = sizeof(desc);
	desc.dwWidth = desc.dwHeight = 1;
	desc.lPitch = sizeof(pixel);
	desc.lpSurface = &pixel;
	const RGBAInfo color(255, 0, 255, 77);
	const auto check = [&](DDPIXELFORMAT _FORMAT, DWORD _PACKED, DWORD _UNUSED, BYTE _A)
	{
		desc.ddpfPixelFormat = _FORMAT;
		auto view = DDrawSurface::fromLock(desc, { 0, 0, 1, 1 });
		ASSERT_TRUE(view);
		pixel = 0;
		view->writePixel(0, 0, color);
		EXPECT_EQ(_PACKED, pixel);
		pixel = _PACKED | _UNUSED;
		const auto capture = view->capture();
		ASSERT_TRUE(capture);
		EXPECT_EQ((std::vector<BYTE>{ 255, 0, 255, _A }), capture->rgbaPixels);
	};
	check(Format(16, 0x03e0, 0x001f, 0x7c00), 0x7fe0, 0x8000, 255);
	check(Format(16, 0x001f, 0xfc00, 0x03e0), 0x03ff, 0, 255);
	check(Format(24, 0xff, 0xff0000, 0xff00), 0x00ffff, 0, 255);
	check(Format(32, 0xff000000, 0xff00, 0xff0000), 0xffff0000, 0x73, 255);
	check(Format(32, 0xff000000, 0xff00, 0xff0000, 0xff), 0xffff004d, 0, 77);
}

TEST(DDrawSurface, ClipsFixedImagesBeforeAddressingEveryFormat)
{
	const RGBAInfo first(17, 70, 193);
	const RGBAInfo second(111, 11, 222);
	const RGBAInfo last(91, 190, 3);
	Image image = MakeImage(3, 2, { first, second, last, last, first, second });
	const auto source = ImageInput::borrow(image);
	for (const Layout& _LAYOUT : g_layouts)
	{
		for (LONG _PITCH : { 23, -23 })
		{
			PaddedSurface buffer(_LAYOUT, 5, 3, _PITCH);
			auto view = DDrawSurface::fromLock(buffer.mDesc, buffer.mBounds);
			ASSERT_TRUE(view);
			view->clear();
			buffer.expectBlack();
			view->draw({ source, { -1, -1, 0, 0 } });
			buffer.expectPixel(0, 0, first);
			buffer.expectPixel(1, 0, second);
			view->draw({ source, { 4, 2, g_low, g_low } });
			buffer.expectPixel(4, 2, first);
			view->draw({ source, { 5, 0, 0, 0 } });
			view->draw({ source, { 0, 3, 0, 0 } });
			view->draw({ source, { -3, -2, 0, 0 } });
			view->draw({ source, { g_high, g_high, 0, 0 } });
			view->draw({ source, { g_low, g_low, 0, 0 } });
			view->draw({ source, buffer.mBounds, static_cast<ScaleMode>(-1) });
			buffer.check(*view);
		}
	}
}

TEST(DDrawSurface, DrawsFixedColumnWithBothPitchDirections)
{
	const std::vector<RGBAInfo> colors{ RGBAInfo(17, 34, 51), RGBAInfo(68, 85, 102), RGBAInfo(119, 136, 153) };
	Image image = MakeImage(1, 3, colors);
	for (LONG _PITCH : { 24, -24 })
	{
		SCOPED_TRACE(_PITCH);
		PaddedSurface buffer(g_argb, 4, 132, _PITCH);
		auto view = DDrawSurface::fromLock(buffer.mDesc, buffer.mBounds);
		ASSERT_TRUE(view);
		view->clear();
		buffer.expectBlack();
		view->draw({ ImageInput::borrow(image), { 1, 1, 2, 131 } });
		for (LONG i = 0; i < 3; ++i)
		{
			buffer.expectPixel(1, 1 + i, colors[i]);
		}
		buffer.check(*view);
	}
}

TEST(DDrawSurface, ClipsFullSignedRangeWithoutLosingSampleOrigin)
{
	const RGBAInfo red(255, 0, 0);
	const RGBAInfo blue(0, 0, 255);
	const RGBAInfo white(255, 255, 255);
	Image image = MakeImage(3, 1, { red, blue, white });
	PaddedSurface buffer(g_argb, 3, 2, -15);
	auto view = DDrawSurface::fromLock(buffer.mDesc, buffer.mBounds);
	ASSERT_TRUE(view);
	const RECT full{ g_low, g_low, g_high, g_high };
	view->draw({ ImageInput::borrow(image), full, ScaleMode::Repeat });
	for (LONG y = 0; y < 2; ++y)
	{
		// 2^31 mod 3 = 2.
		buffer.expectPixel(0, y, white);
		buffer.expectPixel(1, y, red);
		buffer.expectPixel(2, y, blue);
	}
	buffer.check(*view);
	view->draw({ ImageInput::borrow(image), full, ScaleMode::Stretch });
	for (LONG y = 0; y < 2; ++y)
	{
		for (LONG x = 0; x < 3; ++x)
		{
			buffer.expectPixel(x, y, blue);
		}
	}
	buffer.check(*view);
}

TEST(DDrawSurface, RejectsUnsupportedDepthFlagsAndMasks)
{
	PaddedSurface buffer(g_argb, 4, 3, 20);
	DDPIXELFORMAT indexed = Format(8, 0, 0, 0);
	indexed.dwFlags |= DDPF_PALETTEINDEXED8;
	DDPIXELFORMAT missingAlpha = g_argb.format;
	missingAlpha.dwRGBAlphaBitMask = 0;
	DDPIXELFORMAT unexpectedAlpha = g_argb.format;
	unexpectedAlpha.dwFlags = DDPF_RGB;
	for (const DDPIXELFORMAT& _FORMAT : {
		indexed, missingAlpha, unexpectedAlpha, Format(8, 0xe0, 0x1c, 3),
		Format(15, 0xf800, 0x07c0, 0x003e), Format(16, 0xf800, 0x07e0, 0),
		Format(16, 0x7c00, 0x07e0, 0x001f), Format(16, 0xbc00, 0x03e0, 0x001f),
		Format(24, 0xff000000, 0xff00, 0xff), Format(32, 0xff0000, 0xff00, 0xff, 0xff),
		Format(32, 0xff0000, 0xff00, 0xff, 0xf0000000) })
	{
		buffer.mDesc.ddpfPixelFormat = _FORMAT;
		EXPECT_FALSE(DDrawSurface::supports(_FORMAT));
		EXPECT_FALSE(DDrawSurface::fromLock(buffer.mDesc, buffer.mBounds));
	}
	EXPECT_EQ(buffer.mExpected, buffer.mStorage);
}

TEST(DDrawSurface, RejectsInvalidExtentsPitchesAndWrappingAddresses)
{
	PaddedSurface buffer(g_argb, 4, 3, 20);
	DDSURFACEDESC2 desc = buffer.mDesc;
	EXPECT_FALSE(DDrawSurface::fromLock(desc, { 0, 0, 5, 3 }));
	EXPECT_FALSE(DDrawSurface::fromLock(desc, { 0, 0, 4, 2 }));
	desc.dwHeight = 0;
	EXPECT_FALSE(DDrawSurface::fromLock(desc, { 0, 0, 4, 0 }));
	desc = buffer.mDesc;
	for (LONG _PITCH : { 0L, 15L, -15L })
	{
		desc.lPitch = _PITCH;
		EXPECT_FALSE(DDrawSurface::fromLock(desc, buffer.mBounds));
	}
	desc.lPitch = g_low;
	desc.lpSurface = reinterpret_cast<void*>(static_cast<uintptr_t>(128));
	EXPECT_FALSE(DDrawSurface::fromLock(desc, buffer.mBounds));
	desc.lPitch = -20;
	desc.lpSurface = reinterpret_cast<void*>(static_cast<uintptr_t>(39));
	EXPECT_FALSE(DDrawSurface::fromLock(desc, buffer.mBounds));
	desc.lPitch = 20;
	desc.lpSurface = reinterpret_cast<void*>((std::numeric_limits<uintptr_t>::max)() - 54);
	EXPECT_FALSE(DDrawSurface::fromLock(desc, buffer.mBounds));
	desc.lpSurface = nullptr;
	EXPECT_FALSE(DDrawSurface::fromLock(desc, buffer.mBounds));
	EXPECT_EQ(buffer.mExpected, buffer.mStorage);
}
