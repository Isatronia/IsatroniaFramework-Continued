//--------------------------------------------------------------------------------------
// File: CrossfadeReference.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <array>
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

	// Test the sign of (1-t)*left + t*right using the binary digits of t.
	// Bisect only while the signs differ. Scaling both new endpoints by two
	// keeps them integral and their difference constant (less than 2^26).
	[[nodiscard]] inline bool ReferenceNonnegative(__int32 left, __int32 right, double t)
	{
		while (0.0 < t && (0 > left) != (0 > right))
		{
			const __int32 middle = left + right;
			t *= 2;
			if (1.0 <= t)
			{
				left = middle;
				right *= 2;
				t -= 1;
			}
			else
			{
				left *= 2;
				right = middle;
			}
		}
		return 0 <= left;
	}

	// Find the largest byte k for which the unrounded ratio is at least k - 1/2.
	[[nodiscard]] inline __int32 ReferenceRound(__int32 n0, __int32 n1, __int32 d0, __int32 d1, double t)
	{
		if (0.0 == t || 0.5 == t || 1.0 == t)
		{
			const __int32 b = static_cast<__int32>(2 * t);
			const __int32 n = (2 - b) * n0 + b * n1;
			const __int32 d = (2 - b) * d0 + b * d1;
			return (2 * n + d) / (2 * d);
		}
		__int32 low = 0;
		__int32 high = 255;
		while (low < high)
		{
			const __int32 k = (low + high + 1) / 2;
			const __int32 odd = 2 * k - 1;
			if (ReferenceNonnegative(2 * n0 - odd * d0, 2 * n1 - odd * d1, t))
			{
				low = k;
			}
			else
			{
				high = k - 1;
			}
		}
		return low;
	}

	[[nodiscard]] inline Rgba8 ReferenceCrossfade(
		const Rgba8& first, const Rgba8& second, const Rgba8& background, double progress,
		const std::array<unsigned __int8, 3>& rgbMax = { 255, 255, 255 })
	{
		const double t = 0.0 > progress ? 0.0 : (1.0 < progress ? 1.0 : progress);
		const __int32 a = first[3];
		const __int32 b = second[3];
		const __int32 remainingA = (255 - a) * background[3];
		const __int32 remainingB = (255 - b) * background[3];
		const __int32 alphaA = 255 * a + remainingA;
		const __int32 alphaB = 255 * b + remainingB;
		const bool transparent = (0 == a || 1.0 == t) && (0 == b || 0.0 == t);
		Rgba8 output{};
		for (std::size_t i = 0; 3 > i; ++i)
		{
			// Quantize the prior write first. Keep both weighted sums integral
			// until the final native channel decision, then expand for readback.
			const __int32 maximum = rgbMax[i];
			const __int32 stored = (background[i] * maximum + 127) / 255;
			const __int32 left = maximum * a * first[i] + remainingA * stored;
			const __int32 right = maximum * b * second[i] + remainingB * stored;
			const __int32 mixed = transparent ? stored : ReferenceRound(left, right, alphaA, alphaB, t);
			output[i] = static_cast<unsigned __int8>((mixed * 255 + maximum / 2) / maximum);
		}
		output[3] = static_cast<unsigned __int8>(ReferenceRound(alphaA, alphaB, 255, 255, t));
		return output;
	}
}
