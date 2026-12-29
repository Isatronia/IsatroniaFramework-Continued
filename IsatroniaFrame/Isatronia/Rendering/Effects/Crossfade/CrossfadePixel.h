//--------------------------------------------------------------------------------------
// File: CrossfadePixel.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "Isatronia/Resource/RGBInfo.h"

#include <algorithm>
#include <cmath>

namespace Isatronia::Rendering
{
	struct PremultipliedPixel
	{
		double r;
		double g;
		double b;
		double a;
	};

	[[nodiscard]] constexpr double CrossfadeWeight(double _PROGRESS) noexcept
	{
		return std::clamp(_PROGRESS, 0.0, 1.0);
	}

	// Keep the common denominators implicit for integer surfaces. RGB holds
	// channel * alpha in units of 1/255^2, alpha in units of 1/255.
	struct PremultipliedByteProducts
	{
		double r;
		double g;
		double b;
		double a;
	};

	// Retain both integer endpoints when a surface needs an exact rounding decision.
	struct ByteProducts
	{
		unsigned __int32 r;
		unsigned __int32 g;
		unsigned __int32 b;
		unsigned __int32 a;
	};

	[[nodiscard]] inline ByteProducts PremultiplyBytes(const Resource::RGBAInfo& _PIXEL) noexcept
	{
		const unsigned __int32 a = _PIXEL.a;
		return { _PIXEL.r * a, _PIXEL.g * a, _PIXEL.b * a, a };
	}

	[[nodiscard]] inline PremultipliedByteProducts CrossfadeByteProducts(
		const Resource::RGBAInfo& _A, const Resource::RGBAInfo& _B, double _PROGRESS) noexcept
	{
		const ByteProducts a = PremultiplyBytes(_A);
		const ByteProducts b = PremultiplyBytes(_B);
		const double t = CrossfadeWeight(_PROGRESS);
		return { std::lerp(a.r, b.r, t), std::lerp(a.g, b.g, t), std::lerp(a.b, b.b, t), std::lerp(a.a, b.a, t) };
	}

	[[nodiscard]] inline PremultipliedPixel CrossfadePixel(
		const Resource::RGBAInfo& _A, const Resource::RGBAInfo& _B, double _PROGRESS) noexcept
	{
		const PremultipliedByteProducts pixel = CrossfadeByteProducts(_A, _B, _PROGRESS);
		constexpr double divisor = 255.0 * 255.0;
		return { pixel.r / divisor, pixel.g / divisor, pixel.b / divisor, pixel.a / 255.0 };
	}
}
