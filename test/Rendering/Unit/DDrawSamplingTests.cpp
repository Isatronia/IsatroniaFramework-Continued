//--------------------------------------------------------------------------------------
// File: DDrawSamplingTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDrawSurface.h"

#include <array>
#include <utility>
#include <vector>

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::DDrawSurface;
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageInfo;
	using Isatronia::Resource::RGBAInfo;

	// Four ARGB pixels and two padding words per row, as in the original 130-row repro.
	void CheckColumn(ScaleMode mode)
	{
		constexpr DWORD colors[] = { 0xff112233, 0xff445566, 0xff778899 };
		std::vector<RGBAInfo> pixels;
		const LONG height = ScaleMode::Fixed == mode ? 130 : 3;
		if (ScaleMode::Fixed == mode)
		{
			for (LONG y = 0; y < height; ++y)
			{
				pixels.emplace_back(17, 34, static_cast<BYTE>(y));
			}
		}
		else
		{
			pixels = { RGBAInfo(17, 34, 51), RGBAInfo(68, 85, 102), RGBAInfo(119, 136, 153) };
		}
		ImageInfo info;
		info.setSize({ 1, height });
		info.setRGBA(true);
		info.setColorDepth(32);
		info.setBitCnt(4);
		Image image;
		image.setImage(&info, std::move(pixels));
		image.setLoadState(true);

		for (LONG _PITCH : { 24, -24 })
		{
			SCOPED_TRACE(_PITCH);
			std::array<std::array<DWORD, 6>, 132> rows;
			for (auto& _ROW : rows)
			{
				_ROW.fill(0xabababab);
			}
			DDSURFACEDESC2 desc{};
			desc.lpSurface = (0 < _PITCH ? rows.front() : rows.back()).data();
			desc.dwWidth = 4;
			desc.dwHeight = 132;
			desc.lPitch = _PITCH;
			desc.ddpfPixelFormat = { sizeof(DDPIXELFORMAT), DDPF_RGB | DDPF_ALPHAPIXELS, 0, 32,
				0xff0000, 0xff00, 0xff, 0xff000000 };
			auto surface = DDrawSurface::fromLock(desc, { 0, 0, 4, 132 });
			ASSERT_TRUE(surface);
			surface->draw({ ObserverPtr<Image>(&image), { 1, 1, 2, 131 }, mode });

			for (LONG y = 0; y < 132; ++y)
			{
				const std::array<DWORD, 6>& row = rows[0 < _PITCH ? y : 131 - y];
				for (LONG x = 0; x < 6; ++x)
				{
					DWORD expected = 0xabababab;
					if (1 == x && 1 <= y && 130 >= y)
					{
						const LONG i = y - 1;
						expected = ScaleMode::Fixed == mode ? 0xff112200 + i
							: colors[ScaleMode::Stretch == mode ? i * 3 / 130 : i % 3];
					}
					ASSERT_EQ(expected, row[x]) << "x=" << x << " y=" << y;
				}
			}
		}
	}
}

TEST(DDrawSampling, FixedSpansTwoFullTilesAndATail)
{
	CheckColumn(ScaleMode::Fixed);
}

TEST(DDrawSampling, RepeatPreservesPhaseAcrossTiles)
{
	CheckColumn(ScaleMode::Repeat);
}

TEST(DDrawSampling, StretchUsesTheFullDestinationAcrossTiles)
{
	CheckColumn(ScaleMode::Stretch);
}
