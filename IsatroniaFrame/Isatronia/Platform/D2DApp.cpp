
//--------------------------------------------------------------------------------------
// File: D2DApp.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Direct2D rendering backend implementation.
//--------------------------------------------------------------------------------------
#include "D2DApp.h"
#include <thread>
#include <algorithm>

#include "../Framework/Macro.h"
#include "../Resource/Image.h"

namespace Isatronia::Windows
{
	using Isatronia::Resource::RGBAInfo;
	namespace Rendering = Isatronia::Rendering;

	//------------------------------------------------------------------------------
	// Window procedure for the D2D window class
	//------------------------------------------------------------------------------
	LRESULT CALLBACK
		D2DAppMainWndProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam)
	{
		return D2DApp::getApp()->msgProc(hwnd, mMessage, wParam, lParam);
	}

	//------------------------------------------------------------------------------
	// Constructor / Destructor
	//------------------------------------------------------------------------------
	D2DApp::D2DApp(HINSTANCE hInstance)
		: App(hInstance)
		, mD2DFactory(nullptr)
		, mRenderTarget(nullptr)
		, mDWriteFactory(nullptr)
		, mWICFactory(nullptr)
		, mTextBrush(nullptr)
		, mTextFormat(nullptr)
		, mDpiX(96.0f)
		, mDpiY(96.0f)
		, mComInitialized(false)
		, mFrameCounter(0)
		, mCurrentFrameStartTime{}
		, mHasFrameStartTime(false)
		, mLastFrameTiming{}
	{
		mRenderingContext = this;
	}

	D2DApp::~D2DApp()
	{
		stopRendering();
		if (mComInitialized)
		{
			CoUninitialize();
			mComInitialized = false;
		}
	}

	//------------------------------------------------------------------------------
	// initialize - entry point called from WinMain
	//------------------------------------------------------------------------------
	void D2DApp::initialize()
	{
		if (!initMainWindow())
		{
			MessageBoxA(0, "InitWindow Failed.", "", MB_OK);
			throw std::runtime_error("InitWindow Failed.");
		}

		if (!initD2D())
		{
			MessageBoxA(0, "initD2D Failed.", "", MB_OK);
			throw std::runtime_error("initD2D Failed.");
		}

		onResize();
	}

	//------------------------------------------------------------------------------
	// initMainWindow - register & create a window for D2D rendering
	//------------------------------------------------------------------------------
	bool D2DApp::initMainWindow()
	{
		if (nullptr == mhAppInst)
		{
			MessageBoxW(0, L"Null instance.", 0, MB_OK);
			return false;
		}

		WNDCLASSEX wc;
		memset(&wc, 0, sizeof(wc));

		wc.cbSize       = sizeof(WNDCLASSEX);
		wc.style        = CS_DBLCLKS | CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc  = D2DAppMainWndProc;
		wc.cbClsExtra   = 0;
		wc.cbWndExtra   = 0;
		wc.hInstance    = mhAppInst;
		wc.hIcon        = LoadIcon(NULL, IDI_APPLICATION);
		wc.hCursor      = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
		wc.lpszMenuName = NULL;
		wc.lpszClassName = L"D2DMainWnd";
		wc.hIconSm      = LoadIcon(NULL, IDI_APPLICATION);

		if (!RegisterClassEx(&wc) && ERROR_CLASS_ALREADY_EXISTS != GetLastError())
		{
			MessageBoxW(0, L"RegisterClass Failed.", 0, MB_OK);
			return false;
		}

		RECT r = { 0, 0, mClientWidth, mClientHeight };
		AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, false);
		__int32 width  = r.right - r.left;
		__int32 height = r.bottom - r.top;

		mhMainWnd = CreateWindowEx(
			NULL,
			L"D2DMainWnd",
			mMainWndCaption.c_str(),
			WS_OVERLAPPEDWINDOW,
			0, 0,
			width, height,
			NULL,
			NULL,
			mhAppInst,
			NULL
		);

		if (!mhMainWnd)
		{
			MessageBoxW(0, L"CreateWindow Failed.", 0, MB_OK);
			return false;
		}

		ShowWindow(mhMainWnd, SW_SHOW);
		UpdateWindow(mhMainWnd);
		return true;
	}

	//------------------------------------------------------------------------------
	// initD2D - create D2D factory, render target, DWrite factory, WIC factory
	//------------------------------------------------------------------------------
	bool D2DApp::initD2D()
	{
		HRESULT hr;

		// COM initialization (required by WIC)
		hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE)
		{
			mComInitialized = true;
		}

		// Create Direct2D factory
		hr = D2D1CreateFactory(
			D2D1_FACTORY_TYPE_SINGLE_THREADED,
			__uuidof(ID2D1Factory),
			reinterpret_cast<void**>(&mD2DFactory)
		);
		if (FAILED(hr))
		{
			__POSTERR("Failed to create Direct2D factory.");
			return false;
		}

		// Query desktop DPI
		mDpiX = static_cast<float>(GetDpiForWindow(mhMainWnd));
		mDpiY = mDpiX;

		// Create DirectWrite factory
		hr = DWriteCreateFactory(
			DWRITE_FACTORY_TYPE_SHARED,
			__uuidof(IDWriteFactory),
			reinterpret_cast<IUnknown**>(&mDWriteFactory)
		);
		if (FAILED(hr))
		{
			__POSTERR("Failed to create DirectWrite factory.");
			return false;
		}

		// Create WIC imaging factory (for optional bitmap decoding)
		hr = CoCreateInstance(
			CLSID_WICImagingFactory,
			nullptr,
			CLSCTX_INPROC_SERVER,
			IID_PPV_ARGS(&mWICFactory)
		);
		if (FAILED(hr))
		{
			__POSTERR("Failed to create WIC imaging factory.");
			return false;
		}

		// Create hardware-accelerated render target (96 DPI for 1:1 pixel mapping)
		RECT rc;
		GetClientRect(mhMainWnd, &rc);

		D2D1_RENDER_TARGET_PROPERTIES rtProps =
			D2D1::RenderTargetProperties(
				D2D1_RENDER_TARGET_TYPE_DEFAULT,
				D2D1::PixelFormat(
					DXGI_FORMAT_B8G8R8A8_UNORM,
					D2D1_ALPHA_MODE_PREMULTIPLIED
				),
				96.0f,
				96.0f
			);

		D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps =
			D2D1::HwndRenderTargetProperties(
				mhMainWnd,
				D2D1::SizeU(
					static_cast<UINT32>(rc.right - rc.left),
					static_cast<UINT32>(rc.bottom - rc.top)
				)
			);

		hr = mD2DFactory->CreateHwndRenderTarget(
			&rtProps,
			&hwndProps,
			&mRenderTarget
		);
		if (FAILED(hr))
		{
			__POSTERR("Failed to create D2D render target.");
			return false;
		}

		return createD2DResources();
	}

	bool D2DApp::createD2DResources()
	{
		if (nullptr == mD2DFactory || nullptr == mDWriteFactory || nullptr == mRenderTarget)
		{
			return false;
		}

		HRESULT hr = mRenderTarget->CreateSolidColorBrush(
			D2D1::ColorF(D2D1::ColorF::White),
			&mTextBrush
		);
		if (FAILED(hr))
		{
			__POSTERR("Failed to create D2D text brush.");
			return false;
		}

		hr = mDWriteFactory->CreateTextFormat(
			L"Consolas",
			nullptr,
			DWRITE_FONT_WEIGHT_NORMAL,
			DWRITE_FONT_STYLE_NORMAL,
			DWRITE_FONT_STRETCH_NORMAL,
			16.0f,
			L"en-US",
			&mTextFormat
		);
		if (FAILED(hr))
		{
			__POSTERR("Failed to create DWrite text format.");
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------
	// onResize - resize the D2D render target when the window changes
	//------------------------------------------------------------------------------
	void D2DApp::onResize()
	{
		if (mRenderTarget)
		{
			RECT rc;
			GetClientRect(mhMainWnd, &rc);
			D2D1_SIZE_U size = D2D1::SizeU(
				static_cast<UINT32>(rc.right - rc.left),
				static_cast<UINT32>(rc.bottom - rc.top)
			);
			mRenderTarget->Resize(size);
		}
	}

	//------------------------------------------------------------------------------
	// Update - base override, does nothing by default
	//------------------------------------------------------------------------------
	void D2DApp::update(const Framework::Timer& Timer)
	{
		// Subclasses override this for per-frame game logic.
	}

	//------------------------------------------------------------------------------
	// submitRenderTask - thread-safe push onto the draw queue
	//------------------------------------------------------------------------------
	void D2DApp::submitRenderTask(Rendering::RenderCommand2D&& target)
	{
		std::lock_guard<std::mutex> lock(mQueueMutex);
		mRenderingTargets.push(std::move(target));
	}

	//------------------------------------------------------------------------------
	// beginFrame - record frame start timestamp for host software timing
	//------------------------------------------------------------------------------
	void D2DApp::beginFrame()
	{
		mCurrentFrameStartTime = Framework::Clock::now();
		mHasFrameStartTime = true;
	}

	//------------------------------------------------------------------------------
	// lastFrameTiming - return most recent host software timing record
	//------------------------------------------------------------------------------
	Rendering::FrameTimingRecord D2DApp::lastFrameTiming() const
	{
		return mLastFrameTiming;
	}

	void D2DApp::clearPendingFrameData()
	{
		{
			std::lock_guard<std::mutex> lock(mQueueMutex);
			std::queue<Rendering::RenderCommand2D>().swap(mRenderingTargets);
		}
		mDebugTexts.clear();
	}

	//------------------------------------------------------------------------------
	// startRendering - drain the render queue via Direct2D
	//------------------------------------------------------------------------------
	void D2DApp::startRendering()
	{
		++mFrameCounter;
		const Framework::TimePoint frameStart = mHasFrameStartTime
			? mCurrentFrameStartTime
			: Framework::Clock::now();
		mHasFrameStartTime = false;

		if (nullptr == mRenderTarget || mStopFlag.load())
		{
			clearPendingFrameData();
			const Framework::TimePoint failTime = Framework::Clock::now();
			mLastFrameTiming = {};
			mLastFrameTiming.frameIndex = mFrameCounter;
			mLastFrameTiming.frameStartTime = frameStart;
			mLastFrameTiming.presentCallStartTime = failTime;
			mLastFrameTiming.presentCallEndTime = failTime;
			mLastFrameTiming.status = Rendering::FramePresentStatus::Failed;
			mLastFrameTiming.errorCode = static_cast<__int32>(E_FAIL);
			return;
		}

		mRenderTarget->BeginDraw();
		mRenderTarget->SetTransform(D2D1::Matrix3x2F::Identity());
		mRenderTarget->Clear(D2D1::ColorF(0, 0, 0, 1.0f));

		while (!mRenderingTargets.empty())
		{
			Rendering::RenderCommand2D target;
			{
				std::lock_guard<std::mutex> lock(mQueueMutex);
				if (mRenderingTargets.empty())
					break;
				target = std::move(mRenderingTargets.front());
				mRenderingTargets.pop();
			}

			if (nullptr == target.image.get() || !target.image->isLoaded())
				continue;

			ID2D1Bitmap* bitmap = getOrCreateBitmap(target.image);
			if (!bitmap)
				continue;

			RECT srcRect = target.image->getImageRect();
			drawBitmapForMode(bitmap, srcRect, target.destination, target.scaleMode);
		}

		for (const auto& _ENTRY : mDebugTexts)
		{
		if (nullptr == mTextBrush || nullptr == mTextFormat)
				break;

			const D2D1_RECT_F textRect = D2D1::RectF(
				static_cast<float>(_ENTRY.x),
				static_cast<float>(_ENTRY.y),
				static_cast<float>(_ENTRY.x) + static_cast<float>(mClientWidth),
				static_cast<float>(_ENTRY.y) + 64.0f
			);
			mRenderTarget->DrawText(
				_ENTRY.text.c_str(),
				static_cast<UINT32>(_ENTRY.text.size()),
				mTextFormat,
				textRect,
				mTextBrush,
				D2D1_DRAW_TEXT_OPTIONS_NONE,
				DWRITE_MEASURING_MODE_NATURAL
			);
		}
		mDebugTexts.clear();

		const Framework::TimePoint callStart = Framework::Clock::now();
		const HRESULT hr = mRenderTarget->EndDraw();
		const Framework::TimePoint callEnd = Framework::Clock::now();

		mLastFrameTiming = {};
		mLastFrameTiming.frameIndex = mFrameCounter;
		mLastFrameTiming.frameStartTime = frameStart;
		mLastFrameTiming.presentCallStartTime = callStart;
		mLastFrameTiming.presentCallEndTime = callEnd;
		mLastFrameTiming.status = SUCCEEDED(hr)
			? Rendering::FramePresentStatus::Succeeded
			: Rendering::FramePresentStatus::Failed;
		mLastFrameTiming.errorCode = SUCCEEDED(hr) ? 0 : static_cast<__int32>(hr);

		// If the render target was lost (e.g. alt-tab, mode switch), recreate it
		if (D2DERR_RECREATE_TARGET == hr)
		{
			ReleaseCOM(mTextFormat);
			ReleaseCOM(mTextBrush);
			ReleaseCOM(mRenderTarget);

			RECT rc;
			GetClientRect(mhMainWnd, &rc);
			D2D1_RENDER_TARGET_PROPERTIES rtProps =
				D2D1::RenderTargetProperties(
					D2D1_RENDER_TARGET_TYPE_DEFAULT,
					D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
					96.0f, 96.0f
				);
			D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps =
				D2D1::HwndRenderTargetProperties(
					mhMainWnd,
					D2D1::SizeU(
						static_cast<UINT32>(rc.right - rc.left),
						static_cast<UINT32>(rc.bottom - rc.top)
					)
				);
			mD2DFactory->CreateHwndRenderTarget(&rtProps, &hwndProps, &mRenderTarget);
			createD2DResources();
			mStopFlag.store(false);
		}
	}

	void D2DApp::drawDebugText(__int32 x, __int32 y, const std::wstring& text)
	{
		mDebugTexts.push_back({ x, y, text });
	}

	//------------------------------------------------------------------------------
	// stopRendering - release all D2D resources gracefully
	//------------------------------------------------------------------------------
	void D2DApp::stopRendering()
	{
		mStopFlag.store(true);

		clearPendingFrameData();

		// Release cached D2D bitmaps
		for (auto& [id, bmp] : mBitmapCache)
		{
			ReleaseCOM(bmp);
		}
		mBitmapCache.clear();

		// Release D2D / DWrite / WIC objects
		ReleaseCOM(mTextFormat);
		ReleaseCOM(mTextBrush);
		ReleaseCOM(mRenderTarget);
		ReleaseCOM(mDWriteFactory);
		ReleaseCOM(mWICFactory);
		ReleaseCOM(mD2DFactory);
	}

	//------------------------------------------------------------------------------
	// getOrCreateBitmap - convert engine Image to a cached ID2D1Bitmap
	//------------------------------------------------------------------------------
	ID2D1Bitmap* D2DApp::getOrCreateBitmap(const Framework::ObserverPtr<Image>& image)
	{
		if (nullptr == image.get() || !image->isLoaded() || !mRenderTarget)
			return nullptr;

		size_t imageId = image->getId();

		// Return cached bitmap if still valid
		{
			auto it = mBitmapCache.find(imageId);
			if (it != mBitmapCache.end() && it->second)
				return it->second;
		}

		// Gather image info
		const Isatronia::Resource::ImageInfo& imgInfo = image->getImageInfo();
		UINT32 width  = static_cast<UINT32>(imgInfo.getWidth());
		UINT32 height = static_cast<UINT32>(imgInfo.getHeight());

		if (0 == width || 0 == height)
			return nullptr;

		const auto& pixels = image->getImage();
		size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);

		// Convert RGBA -> BGRA (B8G8R8A8 format expected by Direct2D)
		std::vector<UCHAR> bgraBuffer(pixelCount * 4);
		for (size_t i = 0; i < pixelCount; ++i)
		{
			bgraBuffer[i * 4 + 0] = pixels[i].b;  // B
			bgraBuffer[i * 4 + 1] = pixels[i].g;  // G
			bgraBuffer[i * 4 + 2] = pixels[i].r;  // R
			bgraBuffer[i * 4 + 3] = pixels[i].a;  // A
		}

		D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
			D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
			mDpiX,
			mDpiY
		);

		ID2D1Bitmap* bitmap = nullptr;
		HRESULT hr = mRenderTarget->CreateBitmap(
			D2D1::SizeU(width, height),
			bgraBuffer.data(),
			width * 4,  // stride = width * 4 bytes
			&props,
			&bitmap
		);

		if (FAILED(hr) || !bitmap)
			return nullptr;

		mBitmapCache[imageId] = bitmap;
		return bitmap;
	}

	//------------------------------------------------------------------------------
	// drawBitmapForMode - render a bitmap with the specified plot mode
	//------------------------------------------------------------------------------
	void D2DApp::drawBitmapForMode(
		ID2D1Bitmap* bitmap,
		const RECT& srcRect,
		const RECT& dstRect,
		Rendering::ScaleMode mode)
	{
		if (!bitmap || !mRenderTarget)
			return;

		UINT32 bmpW = bitmap->GetSize().width;
		UINT32 bmpH = bitmap->GetSize().height;

		switch (mode)
		{
		case Rendering::ScaleMode::Fixed:
		{
			// Draw at native bitmap size, positioned at dstRect origin
			D2D1_RECT_F d2dDest = D2D1::RectF(
				static_cast<float>(dstRect.left),
				static_cast<float>(dstRect.top),
				static_cast<float>(dstRect.left) + static_cast<float>(bmpW),
				static_cast<float>(dstRect.top)  + static_cast<float>(bmpH)
			);
			mRenderTarget->DrawBitmap(
				bitmap,
				d2dDest,
				1.0f,
				D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
			);
			break;
		}
		case Rendering::ScaleMode::Stretch:
		{
			// Stretch bitmap to fill the destination rectangle
			D2D1_RECT_F d2dDest = D2D1::RectF(
				static_cast<float>(dstRect.left),
				static_cast<float>(dstRect.top),
				static_cast<float>(dstRect.right),
				static_cast<float>(dstRect.bottom)
			);
			mRenderTarget->DrawBitmap(
				bitmap,
				d2dDest,
				1.0f,
				D2D1_BITMAP_INTERPOLATION_MODE_LINEAR
			);
			break;
		}
		case Rendering::ScaleMode::Repeat:
		{
			// Tile the bitmap across the destination rectangle
			LONG tileW = static_cast<LONG>(bmpW);
			LONG tileH = static_cast<LONG>(bmpH);

			for (LONG y = dstRect.top; y < dstRect.bottom; y += tileH)
			{
				for (LONG x = dstRect.left; x < dstRect.right; x += tileW)
				{
					D2D1_RECT_F tileRect = D2D1::RectF(
						static_cast<float>(x),
						static_cast<float>(y),
						static_cast<float>(x + tileW),
						static_cast<float>(y + tileH)
					);
					mRenderTarget->DrawBitmap(
						bitmap,
						tileRect,
						1.0f,
						D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
					);
				}
			}
			break;
		}
		}
	}

} // namespace Isatronia::Windows

