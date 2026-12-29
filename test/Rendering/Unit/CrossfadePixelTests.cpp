//--------------------------------------------------------------------------------------
// File: CrossfadePixelTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Isatronia/Rendering/Effects/Crossfade/CrossfadePixel.h"
#include "Support/CrossfadeReference.h"

#include <gtest/gtest.h>

#include <cmath>

namespace
{
	using Isatronia::Rendering::CrossfadePixel;
	using Isatronia::Rendering::PremultipliedPixel;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::TestSupport::ReferenceCrossfade;
	using Isatronia::TestSupport::Rgba8;

	TEST(CrossfadePixel, OnlyImageProgressIsClamped)
	{
		EXPECT_DOUBLE_EQ(-2.0, std::lerp(2.0, 6.0, -1.0));
		EXPECT_DOUBLE_EQ(10.0, std::lerp(2.0, 6.0, 2.0));
		const double expected[] = { 0.0, 0.0, 0.5, 1.0, 1.0 };
		const RGBAInfo black(0, 0, 0);
		const RGBAInfo white(255, 255, 255);
		size_t i = 0;
		for (double _P : Isatronia::TestSupport::g_crossfadeProgress)
		{
			SCOPED_TRACE(_P);
			const PremultipliedPixel pixel = CrossfadePixel(black, white, _P);
			EXPECT_DOUBLE_EQ(expected[i], pixel.r);
			EXPECT_DOUBLE_EQ(expected[i], pixel.g);
			EXPECT_DOUBLE_EQ(expected[i], pixel.b);
			EXPECT_DOUBLE_EQ(1.0, pixel.a);
			++i;
		}
	}

	TEST(CrossfadePixel, InvisibleColorsContributeNothing)
	{
		const RGBAInfo invisibleBlue(0, 0, 255, 0);
		for (unsigned __int8 _OPACITY : std::array<unsigned __int8, 2>{ 0, 255 })
		{
			const PremultipliedPixel pixel = CrossfadePixel(invisibleBlue, RGBAInfo(255, 0, 0, _OPACITY), 0.5);
			const double weight = 0 == _OPACITY ? 0.0 : 0.5;
			EXPECT_DOUBLE_EQ(weight, pixel.r);
			EXPECT_DOUBLE_EQ(0.0, pixel.g);
			EXPECT_DOUBLE_EQ(0.0, pixel.b);
			EXPECT_DOUBLE_EQ(weight, pixel.a);
		}
	}

	TEST(CrossfadePixel, RetainsFractionalPremultipliedChannels)
	{
		const PremultipliedPixel pixel = CrossfadePixel(RGBAInfo(30, 60, 90, 51), RGBAInfo(80, 40, 0, 153), 0.25);
		EXPECT_DOUBLE_EQ(16.5 / 255.0, pixel.r);
		EXPECT_DOUBLE_EQ(15.0 / 255.0, pixel.g);
		EXPECT_DOUBLE_EQ(13.5 / 255.0, pixel.b);
		EXPECT_DOUBLE_EQ(0.3, pixel.a);
	}

	TEST(CrossfadePixel, PreservesHalfUnitsBeforeSurfaceComposition)
	{
		const auto pixel = Isatronia::Rendering::CrossfadeByteProducts(
			RGBAInfo(0, 0, 255, 0), RGBAInfo(85, 0, 0, 147), 0.5);
		EXPECT_EQ(6247.5, pixel.r);
		EXPECT_EQ(0.0, pixel.b);
		EXPECT_EQ(73.5, pixel.a);
	}

	TEST(CrossfadeReference, RoundsOnceToNativeChannelWidths)
	{
		const Rgba8 black{ 0, 0, 0, 255 };
		const Rgba8 white{ 255, 255, 255, 255 };
		EXPECT_EQ((Rgba8{ 132, 130, 132, 255 }), ReferenceCrossfade(black, white, black, 0.5, { 31, 63, 31 }));
		// Red 4 rounds to zero in RGB565 before the next draw.
		EXPECT_EQ(0, ReferenceCrossfade({}, {}, { 4, 0, 0, 255 }, 0.5, { 31, 63, 31 })[0]);
	}

	TEST(CrossfadeReference, MatchesHandCalculatedMidpoints)
	{
		for (const auto& _CASE : Isatronia::TestSupport::g_crossfadeCases)
		{
			EXPECT_EQ(_CASE.midpoint, ReferenceCrossfade(_CASE.first, _CASE.second, _CASE.background, 0.5));
		}
	}

	TEST(CrossfadeReference, RoundsExactHalvesUpOverTranslucentBlack)
	{
		const Rgba8 transparent{};
		const Rgba8 color{ 21, 20, 22, 51 };
		const Rgba8 background{ 0, 0, 0, 51 };
		// The visible color weight is 5/14. Red is exactly 7.5, green and blue straddle it.
		const Rgba8 expected{ 8, 7, 8, 71 };
		EXPECT_EQ(expected, ReferenceCrossfade(transparent, color, background, 0.5));
		EXPECT_EQ(expected, ReferenceCrossfade(color, transparent, background, 0.5));
	}

	TEST(CrossfadeReference, RoundsInvariantHalfUpAtNonMidpoints)
	{
		// Both endpoint composites have red 42.5, so every mixture does too.
		const Rgba8 a{ 138, 0, 0, 64 };
		const Rgba8 b{ 53, 0, 0, 192 };
		const Rgba8 d{ 0, 0, 0, 192 };
		EXPECT_EQ((Rgba8{ 43, 0, 0, 214 }), ReferenceCrossfade(a, b, d, 0.2));
		EXPECT_EQ((Rgba8{ 43, 0, 0, 217 }), ReferenceCrossfade(a, b, d, 0.3));
		EXPECT_EQ((Rgba8{ 43, 0, 0, 220 }), ReferenceCrossfade(a, b, d, 0.4));
	}

	TEST(CrossfadeReference, DistinguishesAdjacentProgressValuesAtAHalf)
	{
		const double below = std::nextafter(0.25, 0.0);
		const double above = std::nextafter(0.25, 1.0);
		const Rgba8 a{ 42, 43, 0, 255 };
		const Rgba8 b{ 44, 41, 0, 255 };
		EXPECT_EQ((Rgba8{ 42, 43, 0, 255 }), ReferenceCrossfade(a, b, {}, below));
		EXPECT_EQ((Rgba8{ 43, 43, 0, 255 }), ReferenceCrossfade(a, b, {}, 0.25));
		EXPECT_EQ((Rgba8{ 43, 42, 0, 255 }), ReferenceCrossfade(a, b, {}, above));
		const Rgba8 low{ 0, 0, 0, 50 };
		const Rgba8 high{ 0, 0, 0, 52 };
		EXPECT_EQ(50, ReferenceCrossfade(low, high, {}, below)[3]);
		EXPECT_EQ(51, ReferenceCrossfade(low, high, {}, 0.25)[3]);
		EXPECT_EQ(51, ReferenceCrossfade(low, high, {}, above)[3]);
	}

	TEST(CrossfadeReference, CompositesOnceBeforeRounding)
	{
		const Rgba8 transparent{ 0, 0, 255, 0 };
		const Rgba8 red{ 255, 0, 0, 255 };
		const Rgba8 white{ 255, 255, 255, 255 };
		const Rgba8 halfBlue{ 0, 0, 255, 128 };
		EXPECT_EQ((Rgba8{ 170, 0, 85, 192 }), ReferenceCrossfade(transparent, red, halfBlue, 0.5));
		EXPECT_EQ(transparent, ReferenceCrossfade(transparent, red, transparent, -1.0));
		EXPECT_EQ(red, ReferenceCrossfade(transparent, red, halfBlue, 2.0));
		EXPECT_EQ((Rgba8{ 255, 128, 128, 255 }), ReferenceCrossfade(transparent, red, white, 0.5));
		const Rgba8 roundedRed{ 255, 0, 0, 128 };
		EXPECT_EQ((Rgba8{ 255, 127, 127, 255 }), ReferenceCrossfade(roundedRed, roundedRed, white, 0.5));
	}
}
