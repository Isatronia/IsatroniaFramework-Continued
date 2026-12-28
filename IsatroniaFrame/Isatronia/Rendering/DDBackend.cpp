//--------------------------------------------------------------------------------------
// File: DDBackend.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "DDBackend.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <system_error>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#pragma comment(lib, "ddraw.lib")
#pragma comment(lib, "dxguid.lib")

namespace Isatronia::Rendering
{
	namespace
	{
		constexpr DWORD g_maxExtent = (std::numeric_limits<LONG>::max)();

		void RequireSuccess(HRESULT _HR, const char* _STEP)
		{
			if (FAILED(_HR))
			{
				throw std::runtime_error(std::string("DirectDraw ") + _STEP + " failed, HRESULT " + std::to_string(_HR));
			}
		}

		BackendFrameResult EarlyFailure(HRESULT _HR)
		{
			const Framework::TimePoint failure = Framework::Clock::now();
			return { failure, failure, static_cast<__int32>(_HR), std::nullopt };
		}

		DWORD ChannelMax(DWORD _MASK)
		{
			return 0 == _MASK ? 0 : _MASK >> std::countr_zero(_MASK);
		}

		bool SupportedFormat(const DDPIXELFORMAT& format)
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
				return 0 == alpha && 0xffff >= rgb && 31 == r && 31 == b && (31 == g || (16 == bits && 63 == g));
			}
			return 255 == r && 255 == g && 255 == b
				&& ((24 == bits && 0xffffff == rgb && 0 == alpha)
					|| (32 == bits && (0 == alpha || 255 == ChannelMax(alpha))));
		}

		HRESULT CheckBackBuffer(IDirectDrawSurface7& _SURFACE)
		{
			DDPIXELFORMAT format{};
			format.dwSize = sizeof(format);
			const HRESULT hr = _SURFACE.GetPixelFormat(&format);
			if (FAILED(hr))
			{
				return hr;
			}
			return SupportedFormat(format) ? DD_OK : DDERR_INVALIDPIXELFORMAT;
		}

		DWORD PixelBytes(const DDSURFACEDESC2& _SURFACE)
		{
			return (_SURFACE.ddpfPixelFormat.dwRGBBitCount + 7) / 8;
		}

		bool ValidLayout(const DDSURFACEDESC2& _SURFACE, const RECT& _BOUNDS)
		{
			if (static_cast<DWORD>(_BOUNDS.right) != _SURFACE.dwWidth
				|| static_cast<DWORD>(_BOUNDS.bottom) != _SURFACE.dwHeight || !SupportedFormat(_SURFACE.ddpfPixelFormat))
			{
				return false;
			}
			const __int64 pitch = std::abs(static_cast<__int64>(_SURFACE.lPitch));
			const __int64 row = static_cast<__int64>(_SURFACE.dwWidth) * PixelBytes(_SURFACE);
			return row <= pitch && pitch * (_SURFACE.dwHeight - 1) + row <= (std::numeric_limits<ptrdiff_t>::max)();
		}

		BYTE* Row(const DDSURFACEDESC2& _SURFACE, DWORD _Y)
		{
			return static_cast<BYTE*>(_SURFACE.lpSurface) + static_cast<ptrdiff_t>(_Y) * _SURFACE.lPitch;
		}

		void ClearSurface(const DDSURFACEDESC2& _SURFACE)
		{
			const DWORD black = _SURFACE.ddpfPixelFormat.dwRGBAlphaBitMask;
			const size_t rowBytes = static_cast<size_t>(_SURFACE.dwWidth) * PixelBytes(_SURFACE);
			for (DWORD y = 0; y < _SURFACE.dwHeight; ++y)
			{
				BYTE* const row = Row(_SURFACE, y);
				if (0 == black)
				{
					std::memset(row, 0, rowBytes);
					continue;
				}
				for (size_t x = 0; x < rowBytes; x += sizeof(black))
				{
					std::memcpy(row + x, &black, sizeof(black));
				}
			}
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

		std::pair<__int32, __int32> FixedModeCalculator(__int32 _X, __int32 _Y, const RECT& _SRC, const RECT& _DEST)
		{
			return { _SRC.left + (_X - _DEST.left), _SRC.top + (_Y - _DEST.top) };
		}

		std::pair<__int32, __int32> StretchModeCalculator(__int32 _X, __int32 _Y, const RECT& _SRC, const RECT& _DEST)
		{
			const float scaleX = static_cast<float>(_SRC.right - _SRC.left) / (_DEST.right - _DEST.left);
			const float scaleY = static_cast<float>(_SRC.bottom - _SRC.top) / (_DEST.bottom - _DEST.top);
			return {
				_SRC.left + static_cast<__int32>((_X - _DEST.left) * scaleX),
				_SRC.top + static_cast<__int32>((_Y - _DEST.top) * scaleY)
			};
		}

		std::pair<__int32, __int32> RepeatModeCalculator(__int32 _X, __int32 _Y, const RECT& _SRC, const RECT& _DEST)
		{
			const __int32 width = _SRC.right - _SRC.left;
			const __int32 height = _SRC.bottom - _SRC.top;
			return {
				0 != width ? _SRC.left + (_X - _DEST.left) % width : _SRC.left,
				0 != height ? _SRC.top + (_Y - _DEST.top) % height : _SRC.top
			};
		}
	}

	DDBackend::~DDBackend()
	{
		stop();
	}

	void DDBackend::initialize(void* window, unsigned __int32 width, unsigned __int32 height)
	{
		stop();
		if (!IsWindow(static_cast<HWND>(window)) || 0 == width || 0 == height
			|| g_maxExtent < width || g_maxExtent < height)
		{
			throw std::runtime_error("DirectDraw requires a valid window and positive client dimensions.");
		}
		try
		{
			_mWindow = static_cast<HWND>(window);
			_mBounds = { 0, 0, static_cast<LONG>(width), static_cast<LONG>(height) };
			RequireSuccess(DirectDrawCreateEx(nullptr, reinterpret_cast<void**>(_mDD.GetAddressOf()),
				IID_IDirectDraw7, nullptr), "DirectDrawCreateEx");
			const DWORD flags = _mFullScreen
				? DDSCL_FULLSCREEN | DDSCL_ALLOWMODEX | DDSCL_EXCLUSIVE | DDSCL_ALLOWREBOOT
				: DDSCL_NORMAL;
			RequireSuccess(_mDD->SetCooperativeLevel(_mWindow, flags), "SetCooperativeLevel");
			if (_mFullScreen)
			{
				RequireSuccess(_mDD->SetDisplayMode(width, height, 32, 0, 0), "SetDisplayMode");
			}
			createSurfaces();
			RequireSuccess(CheckBackBuffer(*_mBackBuffer.Get()), "Back buffer format");
			_mAvailable.store(true);
		}
		catch (...)
		{
			stop();
			throw;
		}
	}

	void DDBackend::createSurfaces()
	{
		DDSURFACEDESC2 desc{};
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DDSD_CAPS;
		desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
		if (_mFullScreen)
		{
			desc.dwFlags |= DDSD_BACKBUFFERCOUNT;
			desc.dwBackBufferCount = 1;
			desc.ddsCaps.dwCaps |= DDSCAPS_COMPLEX | DDSCAPS_FLIP;
		}
		RequireSuccess(_mDD->CreateSurface(&desc, _mPrimary.GetAddressOf(), nullptr), "CreateSurface primary");
		if (_mFullScreen)
		{
			DDSCAPS2 caps{};
			caps.dwCaps = DDSCAPS_BACKBUFFER;
			RequireSuccess(_mPrimary->GetAttachedSurface(&caps, _mBackBuffer.GetAddressOf()), "GetAttachedSurface");
			return;
		}
		RequireSuccess(createBackBuffer(_mBounds.right, _mBounds.bottom), "CreateSurface back buffer");
		Microsoft::WRL::ComPtr<IDirectDrawClipper> clipper;
		RequireSuccess(_mDD->CreateClipper(0, clipper.GetAddressOf(), nullptr), "CreateClipper");
		RequireSuccess(clipper->SetHWnd(0, _mWindow), "SetHWnd");
		RequireSuccess(_mPrimary->SetClipper(clipper.Get()), "SetClipper");
	}

	HRESULT DDBackend::createBackBuffer(DWORD _WIDTH, DWORD _HEIGHT)
	{
		DDSURFACEDESC2 desc{};
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
		desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
		desc.dwWidth = _WIDTH;
		desc.dwHeight = _HEIGHT;
		return _mDD->CreateSurface(&desc, _mBackBuffer.ReleaseAndGetAddressOf(), nullptr);
	}

	void DDBackend::resize(unsigned __int32 width, unsigned __int32 height)
	{
		if (!isAvailable() || _mFullScreen || 0 == width || 0 == height
			|| (static_cast<DWORD>(_mBounds.right) == width && static_cast<DWORD>(_mBounds.bottom) == height))
		{
			return;
		}
		// A pending frame belongs to the old surface. Never publish it against a different client size.
		if ((_mLocked && FAILED(discardFrame())) || g_maxExtent < width || g_maxExtent < height
			|| FAILED(createBackBuffer(width, height)) || FAILED(CheckBackBuffer(*_mBackBuffer.Get())))
		{
			stop();
			return;
		}
		_mBounds = { 0, 0, static_cast<LONG>(width), static_cast<LONG>(height) };
	}

	HRESULT DDBackend::discardFrame() noexcept
	{
		const HRESULT hr = _mLocked ? unlockSurface() : DD_OK;
		_mLocked = false;
		_mDeferred = false;
		_mLockFailure.reset();
		_mSurface = {};
		_mCapture.reset();
		_mOverlay.clear();
		return hr;
	}

	void DDBackend::stop() noexcept
	{
		_mAvailable.store(false);
		discardFrame();
		_mBackBuffer.Reset();
		_mPrimary.Reset();
		_mDD.Reset();
		_mWindow = nullptr;
	}

	void DDBackend::checkSurface(HRESULT _HR)
	{
		if (DDERR_SURFACELOST == _HR)
		{
			_mAvailable.store(false);
		}
	}

	HRESULT DDBackend::lockSurface(DDSURFACEDESC2& _DESC)
	{
		return _mBackBuffer->Lock(nullptr, &_DESC, DDLOCK_SURFACEMEMORYPTR | DDLOCK_WAIT, nullptr);
	}

	HRESULT DDBackend::unlockSurface() noexcept
	{
		return _mBackBuffer->Unlock(nullptr);
	}

	HRESULT DDBackend::presentSurface(IDirectDrawSurface7& _TARGET, RECT _DEST, IDirectDrawSurface7& _SOURCE, RECT _SRC)
	{
		if (_mFullScreen)
		{
			return _TARGET.Flip(nullptr, DDFLIP_WAIT);
		}
		return _TARGET.Blt(&_DEST, &_SOURCE, &_SRC, DDBLT_WAIT, nullptr);
	}

	std::optional<ReadbackImage> DDBackend::captureReadback() const
	{
		ReadbackImage image;
		image.width = _mSurface.dwWidth;
		image.height = _mSurface.dwHeight;
		const unsigned __int64 count = static_cast<unsigned __int64>(image.width) * image.height;
		if (count > image.rgbaPixels.max_size() / 4)
		{
			return std::nullopt;
		}
		image.rgbaPixels.resize(static_cast<size_t>(count) * 4);
		BYTE* out = image.rgbaPixels.data();
		const DDPIXELFORMAT& format = _mSurface.ddpfPixelFormat;
		const DWORD bytes = PixelBytes(_mSurface);
		for (DWORD y = 0; y < image.height; ++y)
		{
			const BYTE* pixel = Row(_mSurface, y);
			for (DWORD x = 0; x < image.width; ++x, pixel += bytes)
			{
				DWORD value = 0;
				std::memcpy(&value, pixel, bytes);
				*out++ = ReadChannel(value, format.dwRBitMask);
				*out++ = ReadChannel(value, format.dwGBitMask);
				*out++ = ReadChannel(value, format.dwBBitMask);
				*out++ = 0 == format.dwRGBAlphaBitMask ? 255 : ReadChannel(value, format.dwRGBAlphaBitMask);
			}
		}
		return image;
	}

	void DDBackend::beginFrame()
	{
		_mSurface = {};
		_mSurface.dwSize = sizeof(_mSurface);
		_mLockFailure.reset();
		const HRESULT hr = isAvailable() ? lockSurface(_mSurface) : E_POINTER;
		_mLocked = SUCCEEDED(hr);
		if (!_mLocked)
		{
			_mLockFailure = EarlyFailure(hr);
			checkSurface(hr);
		}
	}

	std::optional<BackendFrameResult> DDBackend::present(const RenderBatch& batch)
	{
		if (_mLockFailure)
		{
			return std::exchange(_mLockFailure, std::nullopt);
		}
		if (!_mLocked || !isAvailable() || nullptr == _mSurface.lpSurface)
		{
			return EarlyFailure(E_FAIL);
		}
		if (!ValidLayout(_mSurface, _mBounds))
		{
			return EarlyFailure(DDERR_INVALIDPIXELFORMAT);
		}

		try
		{
			ClearSurface(_mSurface);
			for (const RenderCommand2D& _COMMAND : batch.commands)
			{
				renderTargetWithTiling(_COMMAND);
			}
			// GDI needs only the overlay after Blt or Flip. The context releases the batch on return.
			_mOverlay = batch.debugTexts;
		}
		catch (const std::bad_alloc&)
		{
			_mOverlay.clear();
			return EarlyFailure(E_OUTOFMEMORY);
		}
		catch (const std::system_error&)
		{
			// Tile worker launch failed. Already started workers have joined on scope exit.
			return EarlyFailure(E_FAIL);
		}
		if (batch.captureReadback)
		{
			try
			{
				_mCapture = captureReadback();
			}
			catch (const std::bad_alloc&)
			{
				// A missing optional image must not invalidate a completed draw.
				_mCapture.reset();
			}
		}
		_mDeferred = true;
		return std::nullopt;
	}

	std::optional<BackendFrameResult> DDBackend::endFrame()
	{
		if (!_mLocked)
		{
			return std::nullopt;
		}
		const HRESULT unlock = unlockSurface();
		_mLocked = false;
		_mSurface = {};
		checkSurface(unlock);
		if (!_mDeferred)
		{
			return std::nullopt;
		}
		_mDeferred = false;
		auto capture = std::exchange(_mCapture, std::nullopt);
		if (FAILED(unlock))
		{
			_mOverlay.clear();
			return EarlyFailure(unlock);
		}

		RECT dest = _mBounds;
		if (!_mFullScreen)
		{
			POINT origin{};
			if (!ClientToScreen(_mWindow, &origin) || !OffsetRect(&dest, origin.x, origin.y))
			{
				_mOverlay.clear();
				return EarlyFailure(E_FAIL);
			}
		}

		BackendFrameResult result;
		result.presentCallStartTime = Framework::Clock::now();
		const HRESULT hr = presentSurface(*_mPrimary.Get(), dest, *_mBackBuffer.Get(), _mBounds);
		result.presentCallEndTime = Framework::Clock::now();
		if (FAILED(hr))
		{
			result.errorCode = static_cast<__int32>(hr);
			checkSurface(hr);
		}
		else
		{
			result.readback = std::move(capture);
			if (!_mOverlay.empty())
			{
				drawOverlay();
			}
		}
		_mOverlay.clear();
		return result;
	}

	void DDBackend::drawOverlay()
	{
		// A window DC already has a client origin and a visible-region clip.
		HDC dc = _mFullScreen ? nullptr : GetDC(_mWindow);
		if (_mFullScreen)
		{
			checkSurface(_mPrimary->GetDC(&dc));
		}
		if (nullptr != dc)
		{
			const COLORREF foreground = SetTextColor(dc, RGB(255, 255, 255));
			const COLORREF background = SetBkColor(dc, RGB(0, 0, 0));
			const __int32 mode = SetBkMode(dc, TRANSPARENT);
			for (const DebugText2D& _ENTRY : _mOverlay)
			{
				TextOutW(dc, _ENTRY.x, _ENTRY.y, _ENTRY.text.c_str(), static_cast<__int32>(_ENTRY.text.size()));
			}
			SetTextColor(dc, foreground);
			SetBkColor(dc, background);
			SetBkMode(dc, mode);
			if (_mFullScreen)
			{
				checkSurface(_mPrimary->ReleaseDC(dc));
			}
			else
			{
				ReleaseDC(_mWindow, dc);
			}
		}
	}

	void DDBackend::plotPixel(__int32 _X, __int32 _Y, const Resource::RGBAInfo& _COLOR)
	{
		if (0 > _X || 0 > _Y || static_cast<DWORD>(_X) >= _mSurface.dwWidth
			|| static_cast<DWORD>(_Y) >= _mSurface.dwHeight || (0 == _COLOR.r && 255 == _COLOR.g && 0 == _COLOR.b))
		{
			return;
		}

		const DDPIXELFORMAT& format = _mSurface.ddpfPixelFormat;
		const DWORD bytes = PixelBytes(_mSurface);
		const DWORD pixel = PackChannel(_COLOR.r, format.dwRBitMask) | PackChannel(_COLOR.g, format.dwGBitMask)
			| PackChannel(_COLOR.b, format.dwBBitMask)
			| (0 == format.dwRGBAlphaBitMask ? 0 : PackChannel(_COLOR.a, format.dwRGBAlphaBitMask));
		std::memcpy(Row(_mSurface, _Y) + static_cast<size_t>(_X) * bytes, &pixel, bytes);
	}

	void DDBackend::renderTargetWithTiling(const RenderCommand2D& target)
	{
		const RECT dest = ScaleMode::Fixed == target.scaleMode
			? target.image->getTargetRect(target.destination.left, target.destination.top)
			: target.destination;
		const RECT src = target.image->getImageRect();
		constexpr __int32 tileHeight = 64;
		const __int32 height = dest.bottom - dest.top;
		const __int32 tiles = (height + tileHeight - 1) / tileHeight;
		const float scaleY = static_cast<float>(src.bottom) / height;
		std::vector<std::jthread> workers;
		workers.reserve(tiles);
		for (__int32 i = 0; i < tiles; ++i)
		{
			const __int32 top = dest.top + i * tileHeight;
			const __int32 bottom = (std::min)(top + tileHeight, static_cast<__int32>(dest.bottom));
			const RECT tileDest = { dest.left, top, dest.right, bottom };
			const __int32 srcTop = src.top + static_cast<__int32>(i * tileHeight * scaleY);
			const __int32 srcBottom = (std::min)(
				srcTop + static_cast<__int32>((bottom - top) * scaleY), static_cast<__int32>(src.bottom));
			const RECT tileSrc = { src.left, srcTop, src.right, srcBottom };
			workers.emplace_back([this, &target, tileSrc, tileDest]
			{
				drawImageToDDSurface(*target.image, tileSrc, tileDest, target.scaleMode);
			});
		}
		// All tile threads join before the borrowed image leaves the batch.
	}

	void DDBackend::drawImageToDDSurface(Resource::Image& image, const RECT& srcRect, const RECT& destRect, ScaleMode mode)
	{
		decltype(&FixedModeCalculator) calculate = FixedModeCalculator;
		if (ScaleMode::Repeat == mode)
		{
			calculate = RepeatModeCalculator;
		}
		else if (ScaleMode::Stretch == mode)
		{
			calculate = StretchModeCalculator;
		}
		for (__int32 y = destRect.top; y < destRect.bottom; ++y)
		{
			for (__int32 x = destRect.left; x < destRect.right; ++x)
			{
				const auto [srcX, srcY] = calculate(x, y, srcRect, destRect);
				if (srcX < srcRect.left || srcX >= srcRect.right || srcY < srcRect.top || srcY >= srcRect.bottom)
				{
					continue;
				}
				plotPixel(x, y, image.getPixelRGBA(srcX, srcY));
			}
		}
	}
}
