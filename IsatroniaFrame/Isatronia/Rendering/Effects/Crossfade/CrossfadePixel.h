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

	[[nodiscard]] inline PremultipliedByteProducts CrossfadeByteProducts(
		const Resource::RGBAInfo& _A, const Resource::RGBAInfo& _B, double _PROGRESS) noexcept
	{
		const double t = CrossfadeWeight(_PROGRESS);
		const auto channel = [&](unsigned __int8 _X, unsigned __int8 _Y)
		{
			return std::lerp(static_cast<double>(_A.a) * _X, static_cast<double>(_B.a) * _Y, t);
		};
		return { channel(_A.r, _B.r), channel(_A.g, _B.g), channel(_A.b, _B.b),
			std::lerp(static_cast<double>(_A.a), static_cast<double>(_B.a), t) };
	}

	[[nodiscard]] inline PremultipliedPixel CrossfadePixel(
		const Resource::RGBAInfo& _A, const Resource::RGBAInfo& _B, double _PROGRESS) noexcept
	{
		const PremultipliedByteProducts pixel = CrossfadeByteProducts(_A, _B, _PROGRESS);
		constexpr double divisor = 255.0 * 255.0;
		return { pixel.r / divisor, pixel.g / divisor, pixel.b / divisor, pixel.a / 255.0 };
	}
}
