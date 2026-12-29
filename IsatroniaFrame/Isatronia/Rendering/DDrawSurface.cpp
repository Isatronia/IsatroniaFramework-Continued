//--------------------------------------------------------------------------------------
// File: DDrawSurface.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "DDrawSurface.h"
#include "Effects/Crossfade/CrossfadePixel.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <thread>
#include <vector>

namespace Isatronia::Rendering
{
	namespace
	{
		DWORD ChannelMax(DWORD _MASK)
		{
			return 0 == _MASK ? 0 : _MASK >> std::countr_zero(_MASK);
		}

		BYTE ReadChannel(DWORD _PIXEL, DWORD _MASK)
		{
			const DWORD value = (_PIXEL & _MASK) >> std::countr_zero(_MASK);
			const DWORD maximum = ChannelMax(_MASK);
			return static_cast<BYTE>((value * 255 + maximum / 2) / maximum);
		}

		DWORD PackChannel(DWORD _VALUE, DWORD _MASK)
		{
			return ((_VALUE * ChannelMax(_MASK) + 127) / 255) << std::countr_zero(_MASK);
		}

		// N and D are affine in progress. Use the quotient only to locate the
		// nearest half boundary. Test its side before division, with one rounding.
		DWORD RoundBlend(DWORD n0, DWORD n1, DWORD d0, DWORD d1, double t)
		{
			if (0.0 == t || 0 == d1)
			{
				return (n0 + d0 / 2) / d0;
			}
			if (1.0 == t || 0 == d0)
			{
				return (n1 + d1 / 2) / d1;
			}
			const double n = (1.0 - t) * n0 + t * n1;
			const double d = (1.0 - t) * d0 + t * d1;
			const DWORD lower = static_cast<DWORD>(n / d);
			const double boundary = 2.0 * lower + 1.0;
			// N <= 255^3 and D <= 255^2. Both endpoint residuals and their
			// difference are exact integers. FMA retains the sign even at a tie.
			const double left = 2.0 * n0 - boundary * d0;
			const double right = 2.0 * n1 - boundary * d1;
			return lower + (0.0 <= std::fma(right - left, t, left));
		}

		DWORD PixelBytes(const DDPIXELFORMAT& _FORMAT)
		{
			return (_FORMAT.dwRGBBitCount + 7) / 8;
		}

		// A visible offset is at most UINT32_MAX - 1, and the source extent fits a positive LONG.
		size_t SampleIndex(ScaleMode _MODE, __int64 _OFFSET, __int64 _SOURCE, __int64 _EXTENT)
		{
			if (ScaleMode::Stretch == _MODE)
			{
				return static_cast<size_t>(_OFFSET * _SOURCE / _EXTENT);
			}
			return static_cast<size_t>(ScaleMode::Repeat == _MODE ? _OFFSET % _SOURCE : _OFFSET);
		}
	}

	bool DDrawSurface::supports(const DDPIXELFORMAT& format)
	{
		const DWORD bits = format.dwRGBBitCount;
		const DWORD rgb = format.dwRBitMask | format.dwGBitMask | format.dwBBitMask;
		const DWORD alpha = format.dwRGBAlphaBitMask;
		if ((DDPF_RGB != format.dwFlags && (DDPF_RGB | DDPF_ALPHAPIXELS) != format.dwFlags)
			|| (0 != (format.dwFlags & DDPF_ALPHAPIXELS)) != (0 != alpha)
			|| 0 != (rgb & alpha) || 0 != (format.dwRBitMask & format.dwGBitMask)
			|| 0 != ((format.dwRBitMask | format.dwGBitMask) & format.dwBBitMask))
		{
			return false;
		}
		const DWORD r = ChannelMax(format.dwRBitMask);
		const DWORD g = ChannelMax(format.dwGBitMask);
		const DWORD b = ChannelMax(format.dwBBitMask);
		if (15 == bits || 16 == bits)
		{
			const DWORD mask = 15 == bits ? 0x7fff : 0xffff;
			return 0 == alpha && mask >= rgb && 31 == r && 31 == b && (31 == g || (16 == bits && 63 == g));
		}
		return 255 == r && 255 == g && 255 == b
			&& ((24 == bits && 0xffffff == rgb && 0 == alpha)
				|| (32 == bits && (0 == alpha || 255 == ChannelMax(alpha))));
	}

	DDrawSurface::DDrawSurface(const DDSURFACEDESC2& _DESC)
		: _mOrigin(static_cast<BYTE*>(_DESC.lpSurface)), _mWidth(static_cast<LONG>(_DESC.dwWidth)),
		  _mHeight(static_cast<LONG>(_DESC.dwHeight)), _mPitch(_DESC.lPitch),
		  _mBytes(PixelBytes(_DESC.ddpfPixelFormat)), _mFormat(_DESC.ddpfPixelFormat)
	{
	}

	std::optional<DDrawSurface> DDrawSurface::fromLock(const DDSURFACEDESC2& desc, const RECT& bounds)
	{
		if (nullptr == desc.lpSurface || 0 != bounds.left || 0 != bounds.top || 0 >= bounds.right || 0 >= bounds.bottom
			|| static_cast<DWORD>(bounds.right) != desc.dwWidth || static_cast<DWORD>(bounds.bottom) != desc.dwHeight
			|| !supports(desc.ddpfPixelFormat))
		{
			return std::nullopt;
		}

		// lpSurface addresses logical row zero, which can be the highest row in memory.
		const unsigned __int64 pitch = std::abs(static_cast<__int64>(desc.lPitch));
		const unsigned __int64 bytes = static_cast<unsigned __int64>(desc.dwWidth) * PixelBytes(desc.ddpfPixelFormat);
		const unsigned __int64 span = pitch * (desc.dwHeight - 1);
		const uintptr_t origin = reinterpret_cast<uintptr_t>(desc.lpSurface);
		const size_t maxOffset = (std::numeric_limits<ptrdiff_t>::max)();
		if (bytes > pitch || span + bytes > maxOffset
			|| (0 > desc.lPitch && span >= origin)
			|| (0 < desc.lPitch ? span : 0) + bytes - 1 > (std::numeric_limits<uintptr_t>::max)() - origin)
		{
			return std::nullopt;
		}
		return DDrawSurface(desc);
	}

	BYTE* DDrawSurface::row(LONG _Y) const
	{
		return _mOrigin + static_cast<ptrdiff_t>(_Y) * _mPitch;
	}

	void DDrawSurface::clear()
	{
		const DWORD black = _mFormat.dwRGBAlphaBitMask;
		const size_t rowBytes = static_cast<size_t>(_mWidth) * _mBytes;
		for (LONG y = 0; y < _mHeight; ++y)
		{
			BYTE* const line = row(y);
			if (0 == black)
			{
				std::memset(line, 0, rowBytes);
				continue;
			}
			for (size_t x = 0; x < rowBytes; x += sizeof(black))
			{
				std::memcpy(line + x, &black, sizeof(black));
			}
		}
	}

	void DDrawSurface::writePixel(LONG _X, LONG _Y, const Resource::RGBAInfo& _COLOR)
	{
		if (0 > _X || 0 > _Y || _X >= _mWidth || _Y >= _mHeight)
		{
			return;
		}
		const DWORD pixel = PackChannel(_COLOR.r, _mFormat.dwRBitMask) | PackChannel(_COLOR.g, _mFormat.dwGBitMask)
			| PackChannel(_COLOR.b, _mFormat.dwBBitMask)
			| (0 == _mFormat.dwRGBAlphaBitMask ? 0 : PackChannel(_COLOR.a, _mFormat.dwRGBAlphaBitMask));
		std::memcpy(row(_Y) + static_cast<size_t>(_X) * _mBytes, &pixel, _mBytes);
	}

	void DDrawSurface::blendPixel(LONG x, LONG y, const ByteProducts& first, const ByteProducts& second, double t)
	{
		if ((0 == first.a || 1.0 == t) && (0 == second.a || 0.0 == t))
		{
			return;
		}
		BYTE* const address = row(y) + static_cast<size_t>(x) * _mBytes;
		DWORD dest = 0;
		std::memcpy(&dest, address, _mBytes);
		const DWORD alphaMask = _mFormat.dwRGBAlphaBitMask;
		const DWORD destAlpha = 0 == alphaMask ? 255 : ReadChannel(dest, alphaMask);
		const DWORD remainingA = destAlpha * (255 - first.a);
		const DWORD remainingB = destAlpha * (255 - second.a);
		const DWORD alphaA = first.a * 255 + remainingA;
		const DWORD alphaB = second.a * 255 + remainingB;

		// Keep the source products and the destination at native precision.
		// Interpolate the numerators and unrounded alpha, never straight colors.
		const auto blend = [&](DWORD _A, DWORD _B, DWORD _MASK)
		{
			const DWORD shift = std::countr_zero(_MASK);
			const DWORD stored = (dest & _MASK) >> shift;
			const DWORD maximum = ChannelMax(_MASK);
			const DWORD a = _A * maximum + stored * remainingA;
			const DWORD b = _B * maximum + stored * remainingB;
			return RoundBlend(a, b, alphaA, alphaB, t) << shift;
		};
		const DWORD pixel = blend(first.r, second.r, _mFormat.dwRBitMask)
			| blend(first.g, second.g, _mFormat.dwGBitMask) | blend(first.b, second.b, _mFormat.dwBBitMask)
			| (0 == alphaMask ? 0 : PackChannel(RoundBlend(alphaA, alphaB, 255, 255, t), alphaMask));
		std::memcpy(address, &pixel, _mBytes);
	}

	std::optional<ReadbackImage> DDrawSurface::capture() const
	{
		ReadbackImage image;
		image.width = _mWidth;
		image.height = _mHeight;
		const unsigned __int64 count = static_cast<unsigned __int64>(image.width) * image.height;
		if (count > image.rgbaPixels.max_size() / 4)
		{
			return std::nullopt;
		}
		image.rgbaPixels.resize(static_cast<size_t>(count) * 4);
		BYTE* out = image.rgbaPixels.data();
		for (LONG y = 0; y < _mHeight; ++y)
		{
			const BYTE* const line = row(y);
			for (LONG x = 0; x < _mWidth; ++x)
			{
				DWORD value = 0;
				std::memcpy(&value, line + static_cast<size_t>(x) * _mBytes, _mBytes);
				*out++ = ReadChannel(value, _mFormat.dwRBitMask);
				*out++ = ReadChannel(value, _mFormat.dwGBitMask);
				*out++ = ReadChannel(value, _mFormat.dwBBitMask);
				*out++ = 0 == _mFormat.dwRGBAlphaBitMask ? 255 : ReadChannel(value, _mFormat.dwRGBAlphaBitMask);
			}
		}
		return image;
	}

	template<typename DrawPixel>
	void DDrawSurface::drawClipped(const RenderCommand2D& command, const DrawPixel& drawPixel)
	{
		const ScaleMode mode = command.scaleMode;
		if (ScaleMode::Fixed != mode && ScaleMode::Repeat != mode && ScaleMode::Stretch != mode)
		{
			return;
		}
		const Resource::Image& image = *command.image;
		const __int64 sourceWidth = image.getImageInfo().getWidth();
		const __int64 sourceHeight = image.getImageInfo().getHeight();
		const __int64 left = command.destination.left;
		const __int64 top = command.destination.top;
		const __int64 width = ScaleMode::Fixed == mode ? sourceWidth : command.destination.right - left;
		const __int64 height = ScaleMode::Fixed == mode ? sourceHeight : command.destination.bottom - top;

		// Clip before allocating workers or computing addresses. Keep the unclipped origin for every tile.
		const __int64 x0 = (std::max<__int64>)(0, left);
		const __int64 y0 = (std::max<__int64>)(0, top);
		const __int64 x1 = (std::min<__int64>)(_mWidth, left + width);
		const __int64 y1 = (std::min<__int64>)(_mHeight, top + height);
		if (x0 >= x1 || y0 >= y1)
		{
			return;
		}

		constexpr __int64 tileHeight = 64;
		std::vector<std::jthread> workers;
		workers.reserve(static_cast<size_t>((y1 - y0 + tileHeight - 1) / tileHeight));
		for (__int64 start = y0; start < y1; start += tileHeight)
		{
			const __int64 end = (std::min)(start + tileHeight, y1);
			workers.emplace_back([=, &drawPixel]
			{
				for (__int64 y = start; y < end; ++y)
				{
					const size_t offset = SampleIndex(mode, y - top, sourceHeight, height) * static_cast<size_t>(sourceWidth);
					for (__int64 x = x0; x < x1; ++x)
					{
						const size_t index = offset + SampleIndex(mode, x - left, sourceWidth, width);
						drawPixel(static_cast<LONG>(x), static_cast<LONG>(y), index);
					}
				}
			});
		}
		// All tile threads join before the next command and before the image borrow ends.
	}

	void DDrawSurface::draw(const RenderCommand2D& _COMMAND)
	{
		const auto& pixels = _COMMAND.image->getImage();
		drawClipped(_COMMAND, [this, &pixels](LONG _X, LONG _Y, size_t _INDEX)
		{
			const Resource::RGBAInfo& source = pixels[_INDEX];
			if (255 == source.a)
			{
				writePixel(_X, _Y, source);
				return;
			}
			const ByteProducts pixel = PremultiplyBytes(source);
			blendPixel(_X, _Y, pixel, pixel, 0.0);
		});
	}

	void DDrawSurface::draw(const Crossfade& _EFFECT, const RECT& _DESTINATION)
	{
		const auto& first = _EFFECT.first->getImage();
		const auto& second = _EFFECT.second->getImage();
		const double t = CrossfadeWeight(_EFFECT.progress);
		drawClipped({ _EFFECT.first, _DESTINATION }, [this, &first, &second, t](LONG _X, LONG _Y, size_t _INDEX)
		{
			blendPixel(_X, _Y, PremultiplyBytes(first[_INDEX]), PremultiplyBytes(second[_INDEX]), t);
		});
	}
}
