//--------------------------------------------------------------------------------------
// File: DDBackend.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "DDBackend.h"
#include "../Framework/Macro.h"

#include <algorithm>
#include <cstddef>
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
		constexpr unsigned __int32 maxExtent = static_cast<unsigned __int32>((std::numeric_limits<LONG>::max)());
		if (!IsWindow(static_cast<HWND>(window)) || 0 == width || 0 == height
			|| maxExtent < width || maxExtent < height)
		{
			throw std::runtime_error("DirectDraw requires a valid window and positive client dimensions.");
		}
		try
		{
			_mBounds = { 0, 0, static_cast<LONG>(width), static_cast<LONG>(height) };
			RequireSuccess(DirectDrawCreateEx(nullptr, reinterpret_cast<void**>(_mDD.GetAddressOf()),
				IID_IDirectDraw7, nullptr), "DirectDrawCreateEx");
			const DWORD flags = _mFullScreen
				? DDSCL_FULLSCREEN | DDSCL_ALLOWMODEX | DDSCL_EXCLUSIVE | DDSCL_ALLOWREBOOT
				: DDSCL_NORMAL;
			RequireSuccess(_mDD->SetCooperativeLevel(static_cast<HWND>(window), flags), "SetCooperativeLevel");
			if (_mFullScreen)
			{
				RequireSuccess(_mDD->SetDisplayMode(width, height, 32, 0, 0), "SetDisplayMode");
			}
			createSurfaces();
			attachClipper();
			_mPixelFormat.dwSize = sizeof(_mPixelFormat);
			RequireSuccess(_mPrimary->GetPixelFormat(&_mPixelFormat), "GetPixelFormat");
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
		desc = {};
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_CKSRCBLT;
		desc.dwHeight = static_cast<DWORD>(_mBounds.bottom);
		desc.dwWidth = static_cast<DWORD>(_mBounds.right);
		RequireSuccess(_mDD->CreateSurface(&desc, _mBackBuffer.GetAddressOf(), nullptr), "CreateSurface back buffer");
	}

	void DDBackend::attachClipper()
	{
		RequireSuccess(_mDD->CreateClipper(0, _mClipper.GetAddressOf(), nullptr), "CreateClipper");
		alignas(RGNDATA) std::byte storage[sizeof(RGNDATAHEADER) + sizeof(RECT)]{};
		RGNDATA* const region = reinterpret_cast<RGNDATA*>(storage);
		region->rdh = { sizeof(RGNDATAHEADER), RDH_RECTANGLES, 1, sizeof(RECT), _mBounds };
		std::memcpy(storage + sizeof(RGNDATAHEADER), &_mBounds, sizeof(_mBounds));
		RequireSuccess(_mClipper->SetClipList(region, 0), "SetClipList");
		RequireSuccess(_mBackBuffer->SetClipper(_mClipper.Get()), "SetClipper");
	}

	void DDBackend::resize(unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT)
	{
		// Keep the original blit extent. The windowed path only refreshes the primary format.
		if (isAvailable() && 0 != _WIDTH && 0 != _HEIGHT)
		{
			checkSurface(_mPrimary->GetPixelFormat(&_mPixelFormat));
		}
	}

	void DDBackend::stop() noexcept
	{
		_mAvailable.store(false);
		if (_mLocked)
		{
			unlockSurface();
		}
		_mLocked = false;
		_mDeferred = false;
		_mLockFailure.reset();
		_mSurface = {};
		_mPixelFormat = {};
		_mOverlay.clear();
		_mClipper.Reset();
		_mBackBuffer.Reset();
		_mPrimary.Reset();
		_mDD.Reset();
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
		return _mPrimary->Lock(nullptr, &_DESC, DDLOCK_SURFACEMEMORYPTR | DDLOCK_WAIT, nullptr);
	}

	HRESULT DDBackend::unlockSurface() noexcept
	{
		return _mPrimary->Unlock(nullptr);
	}

	HRESULT DDBackend::presentSurface()
	{
		if (_mFullScreen)
		{
			return _mPrimary->Flip(nullptr, DDFLIP_WAIT);
		}
		RECT dest = _mBounds;
		RECT src = _mBounds;
		return _mPrimary->Blt(&dest, _mBackBuffer.Get(), &src, DDBLT_WAIT, nullptr);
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

		try
		{
			for (const ImageCommand& _COMMAND : batch.commands)
			{
				const RenderCommand2D* single = std::get_if<RenderCommand2D>(&_COMMAND);
				if (nullptr == single)
				{
					return EarlyFailure(E_NOTIMPL);
				}
				renderTargetWithTiling(*single);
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
		if (FAILED(unlock))
		{
			_mOverlay.clear();
			return EarlyFailure(unlock);
		}

		BackendFrameResult result;
		result.presentCallStartTime = Framework::Clock::now();
		const HRESULT hr = presentSurface();
		result.presentCallEndTime = Framework::Clock::now();
		if (FAILED(hr))
		{
			result.errorCode = static_cast<__int32>(hr);
			checkSurface(hr);
		}
		else if (!_mOverlay.empty())
		{
			drawOverlay();
		}
		_mOverlay.clear();
		return result;
	}

	void DDBackend::drawOverlay()
	{
		HDC dc = nullptr;
		const HRESULT hr = _mPrimary->GetDC(&dc);
		checkSurface(hr);
		if (SUCCEEDED(hr))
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
			_mPrimary->ReleaseDC(dc);
		}
	}

	void DDBackend::plotPixel(__int32 x, __int32 y, __int32 r, __int32 g, __int32 b, __int32 a)
	{
		// Retain the legacy origin, color key and packing until the surface correctness pass.
		if (0 >= x || 0 >= y || static_cast<DWORD>(x) >= _mSurface.dwWidth
			|| static_cast<DWORD>(y) >= _mSurface.dwHeight || (0 == r && 255 == g && 0 == b))
		{
			return;
		}

		const DWORD bits = _mPixelFormat.dwRGBBitCount;
		const __int32 stride = 16 >= bits ? 2 : 4;
		if (x >= _mSurface.lPitch / stride)
		{
			return;
		}
		const size_t offset = static_cast<size_t>(x) + static_cast<size_t>(y) * (_mSurface.lPitch / stride);
		switch (bits)
		{
		case 15:
			static_cast<USHORT*>(_mSurface.lpSurface)[offset] = static_cast<UCHAR>(__RGB16BIT555(r, g, b));
			break;
		case 16:
			static_cast<USHORT*>(_mSurface.lpSurface)[offset] = static_cast<UCHAR>(__RGB16BIT565(r, g, b));
			break;
		case 24:
			static_cast<UINT*>(_mSurface.lpSurface)[offset] = __RGB32BIT(0, r, g, b);
			break;
		case 32:
			static_cast<UINT*>(_mSurface.lpSurface)[offset] = __RGB32BIT(a, r, g, b);
			break;
		default:
			break;
		}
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
				const Resource::RGBAInfo& color = image.getPixelRGBA(srcX, srcY);
				plotPixel(x, y, color.r, color.g, color.b, color.a);
			}
		}
	}
}
