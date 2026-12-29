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

	[[nodiscard]] inline PremultipliedPixel CrossfadePixel(
		const Resource::RGBAInfo& _A, const Resource::RGBAInfo& _B, double _PROGRESS) noexcept
	{
		const double t = CrossfadeWeight(_PROGRESS);
		const double alphaA = _A.a / 255.0;
		const double alphaB = _B.a / 255.0;
		const auto channel = [=](unsigned __int8 _X, unsigned __int8 _Y)
		{
			return std::lerp(alphaA * _X, alphaB * _Y, t) / 255.0;
		};
		return { channel(_A.r, _B.r), channel(_A.g, _B.g), channel(_A.b, _B.b),
			std::lerp(alphaA, alphaB, t) };
	}
}
