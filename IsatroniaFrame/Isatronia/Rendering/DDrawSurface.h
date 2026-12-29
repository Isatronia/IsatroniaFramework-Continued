//--------------------------------------------------------------------------------------
// File: DDrawSurface.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "RenderTypes.h"

#include <Windows.h>
#include <ddraw.h>

#include <optional>

namespace Isatronia::Rendering
{
	struct ByteProducts;

	/// Internal CPU view. The caller owns the lock and must discard this view on Unlock.
	class DDrawSurface
	{
	public:
		[[nodiscard]] static bool supports(const DDPIXELFORMAT& format);
		[[nodiscard]] static std::optional<DDrawSurface> fromLock(const DDSURFACEDESC2& desc, const RECT& bounds);

		void clear();
		/// Store straight RGBA without blending, quantized to the surface format.
		void writePixel(LONG _X, LONG _Y, const Resource::RGBAInfo& _COLOR);
		/// RenderingContext has validated the borrowed images, pixel counts and matching pair dimensions.
		void draw(const RenderCommand2D& _COMMAND);
		void draw(const Crossfade& _EFFECT, const RECT& _DESTINATION);
		[[nodiscard]] std::optional<ReadbackImage> capture() const;

	private:
		explicit DDrawSurface(const DDSURFACEDESC2& _DESC);
		[[nodiscard]] BYTE* row(LONG _Y) const;
		void blendPixel(LONG x, LONG y, const ByteProducts& first, const ByteProducts& second, double t);
		template<typename DrawPixel>
		void drawClipped(const RenderCommand2D& command, const DrawPixel& drawPixel);

	private:
		BYTE* _mOrigin;
		LONG _mWidth;
		LONG _mHeight;
		LONG _mPitch;
		DWORD _mBytes;
		DDPIXELFORMAT _mFormat;
	};
}
