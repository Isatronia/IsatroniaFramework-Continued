//--------------------------------------------------------------------------------------
// File: CrossfadeReference.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <array>
#include <cmath>
#include <cstddef>

namespace Isatronia::TestSupport
{
	using Rgba8 = std::array<unsigned __int8, 4>;

	struct CrossfadeCase
	{
		Rgba8 first;
		Rgba8 second;
		Rgba8 background;
		Rgba8 midpoint;
	};

	inline constexpr double g_crossfadeProgress[] = { -1.0, 0.0, 0.5, 1.0, 2.0 };
	inline constexpr CrossfadeCase g_crossfadeCases[] = {
		{ { 0, 0, 0, 255 }, { 255, 255, 255, 255 }, { 0, 255, 0, 255 }, { 128, 128, 128, 255 } },
		{ { 0, 0, 255, 0 }, { 255, 0, 0, 255 }, { 0, 0, 0, 255 }, { 128, 0, 0, 255 } },
		{ { 0, 0, 255, 0 }, { 255, 0, 0, 255 }, { 255, 255, 255, 255 }, { 255, 128, 128, 255 } },
		{ { 255, 0, 0, 255 }, { 0, 0, 255, 255 }, { 0, 255, 0, 255 }, { 128, 0, 128, 255 } },
		{ { 255, 0, 0, 0 }, { 0, 0, 255, 0 }, { 23, 45, 67, 255 }, { 23, 45, 67, 255 } }
	};

	// Work in byte units. Each weight is that layer's contribution to the output alpha.
	[[nodiscard]] inline Rgba8 ReferenceCrossfade(
		const Rgba8& first, const Rgba8& second, const Rgba8& background, double progress)
	{
		const double t = 0.0 > progress ? 0.0 : (1.0 < progress ? 1.0 : progress);
		const double a = (1.0 - t) * first[3];
		const double b = t * second[3];
		if (0.0 == a + b)
		{
			return background;
		}
		const double d = (255.0 - a - b) * background[3] / 255.0;
		const double alpha = a + b + d;
		Rgba8 output{};
		for (std::size_t i = 0; 3 > i; ++i)
		{
			output[i] = static_cast<unsigned __int8>(std::lround(
				(a * first[i] + b * second[i] + d * background[i]) / alpha));
		}
		output[3] = static_cast<unsigned __int8>(std::lround(alpha));
		return output;
	}
}
