//--------------------------------------------------------------------------------------
// File: DDBackend.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "DDBackend.h"

#include <limits>
#include <new>
#include <system_error>
#include <stdexcept>
#include <string>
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

		HRESULT CheckBackBuffer(IDirectDrawSurface7& _SURFACE)
		{
			DDPIXELFORMAT format{};
			format.dwSize = sizeof(format);
			const HRESULT hr = _SURFACE.GetPixelFormat(&format);
			if (FAILED(hr))
			{
				return hr;
			}
			return DDrawSurface::supports(format) ? DD_OK : DDERR_INVALIDPIXELFORMAT;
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
		_mSurface.reset();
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
		return _mSurface->capture();
	}

	void DDBackend::beginFrame()
	{
		_mSurface.reset();
		_mLockFailure.reset();
		DDSURFACEDESC2 desc{};
		desc.dwSize = sizeof(desc);
		const HRESULT hr = isAvailable() ? lockSurface(desc) : E_POINTER;
		_mLocked = SUCCEEDED(hr);
		if (!_mLocked)
		{
			_mLockFailure = EarlyFailure(hr);
			checkSurface(hr);
		}
		else if (nullptr == desc.lpSurface)
		{
			_mLockFailure = EarlyFailure(E_FAIL);
		}
		else
		{
			_mSurface = DDrawSurface::fromLock(desc, _mBounds);
		}
	}

	std::optional<BackendFrameResult> DDBackend::present(const RenderBatch& batch)
	{
		if (_mLockFailure)
		{
			return std::exchange(_mLockFailure, std::nullopt);
		}
		if (!_mLocked || !isAvailable())
		{
			return EarlyFailure(E_FAIL);
		}
		if (!_mSurface)
		{
			return EarlyFailure(DDERR_INVALIDPIXELFORMAT);
		}

		try
		{
			_mSurface->clear();
			for (const ImageCommand& _COMMAND : batch.commands)
			{
				if (const CrossfadeCommand* pair = std::get_if<CrossfadeCommand>(&_COMMAND))
				{
					_mSurface->draw(pair->effect, pair->destination);
				}
				else
				{
					_mSurface->draw(std::get<RenderCommand2D>(_COMMAND));
				}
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
		_mSurface.reset();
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
}
