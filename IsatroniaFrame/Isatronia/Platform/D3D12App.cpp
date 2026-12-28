//--------------------------------------------------------------------------------------
// File: D3D12App.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Direct3D 12 rendering backend implementation.
//--------------------------------------------------------------------------------------
#include "D3D12App.h"

#include <stdexcept>
#include <utility>

namespace Isatronia::Windows
{
	namespace Rendering = Isatronia::Rendering;

	LRESULT CALLBACK D3D12AppMainWndProc(HWND _HWND, UINT _MSG, WPARAM _WPARAM, LPARAM _LPARAM)
	{
		App* pApp = D3D12App::getApp();
		if (nullptr == pApp)
		{
			return DefWindowProc(_HWND, _MSG, _WPARAM, _LPARAM);
		}
		return pApp->msgProc(_HWND, _MSG, _WPARAM, _LPARAM);
	}

	D3D12App::D3D12App(HINSTANCE hInstance)
		: App(hInstance)
		, _mCaptureNextReadback(false)
		, _mInitialized(false)
		, _mFrameCounter(0)
		, _mCurrentFrameStartTime{}
		, _mHasFrameStartTime(false)
		, _mLastFrameTiming{}
		, _mLastReadback{}
		, _mHasLastReadback(false)
	{
		mRenderingContext = this;
	}

	D3D12App::~D3D12App()
	{
		stopRendering();
	}

	Rendering::BackendType D3D12App::backendType() const
	{
		return Rendering::BackendType::D3D12;
	}

	bool D3D12App::supports(Rendering::BackendCapability _CAP) const
	{
		switch (_CAP)
		{
		case Rendering::BackendCapability::HardwareAcceleration:
		case Rendering::BackendCapability::AlphaBlending:
		case Rendering::BackendCapability::ShaderSupport:
		case Rendering::BackendCapability::D3D12Support:
			return true;
		default:
			return false;
		}
	}

	void* D3D12App::nativeWindowHandle() const
	{
		return mhMainWnd;
	}

	void D3D12App::submit(Rendering::RenderCommand2D&& _CMD)
	{
		std::lock_guard<std::mutex> lock(_mQueueMutex);
		_mRenderingTargets.push(std::move(_CMD));
	}

	void D3D12App::drawDebugText(__int32 _X, __int32 _Y, const std::wstring& _TEXT)
	{
		std::lock_guard<std::mutex> lock(_mQueueMutex);
		_mDebugTexts.push_back({ _X, _Y, _TEXT });
	}

	void D3D12App::beginFrame()
	{
		_mCurrentFrameStartTime = Framework::Clock::now();
		_mHasFrameStartTime = true;
	}

	void D3D12App::present()
	{
		++_mFrameCounter;
		const Framework::TimePoint frameStart = _mHasFrameStartTime
			? _mCurrentFrameStartTime
			: Framework::Clock::now();
		_mHasFrameStartTime = false;

		// Always drain pending commands and debug text so stale ObserverPtr<Image> entries never leak across frames.
		std::vector<Rendering::RenderCommand2D> commands;
		std::vector<Rendering::DebugText2D> debugTexts;
		bool captureReadback = false;
		{
			std::lock_guard<std::mutex> lock(_mQueueMutex);
			commands.reserve(_mRenderingTargets.size());
			while (!_mRenderingTargets.empty())
			{
				commands.push_back(std::move(_mRenderingTargets.front()));
				_mRenderingTargets.pop();
			}
			debugTexts.swap(_mDebugTexts);
			captureReadback = _mCaptureNextReadback;
			_mCaptureNextReadback = false;
			if (captureReadback)
			{
				_mHasLastReadback = false;
				_mLastReadback = {};
			}
		}

		if (!_mInitialized
			|| !_mDevice.isInitialized()
			|| !_mFrameRing.isInitialized()
			|| !_mRenderer.isInitialized()
			|| _mStopFlag.load())
		{
			recordPresentFailure(frameStart, static_cast<__int32>(E_FAIL));
			return;
		}

		if (0 == _mDevice.width() || 0 == _mDevice.height())
		{
			recordPresentFailure(frameStart, static_cast<__int32>(E_FAIL));
			return;
		}

		const unsigned __int32 frameIndex = _mDevice.currentBackBufferIndex();
		if (!_mRenderer.renderFrame(_mDevice, _mFrameRing, frameIndex, commands, debugTexts, captureReadback))
		{
			recordPresentFailure(frameStart, static_cast<__int32>(E_FAIL));
			return;
		}

		const Framework::TimePoint callStart = Framework::Clock::now();
		const HRESULT hr = _mDevice.presentVSync();
		const Framework::TimePoint callEnd = Framework::Clock::now();

		_mLastFrameTiming = {};
		_mLastFrameTiming.frameIndex = _mFrameCounter;
		_mLastFrameTiming.frameStartTime = frameStart;
		_mLastFrameTiming.presentCallStartTime = callStart;
		_mLastFrameTiming.presentCallEndTime = callEnd;
		_mLastFrameTiming.status = SUCCEEDED(hr)
			? Rendering::FramePresentStatus::Succeeded
			: Rendering::FramePresentStatus::Failed;
		_mLastFrameTiming.errorCode = SUCCEEDED(hr) ? 0 : static_cast<__int32>(hr);

		if (DXGI_ERROR_DEVICE_REMOVED == hr || DXGI_ERROR_DEVICE_RESET == hr || DXGI_ERROR_DEVICE_HUNG == hr)
		{
			_mStopFlag.store(true);
			clearPendingFrameData();
			return;
		}

		if (SUCCEEDED(hr) && captureReadback && _mRenderer.hasPendingReadback())
		{
			Rendering::ReadbackImage captured;
			const bool ok = _mRenderer.consumeReadback(_mDevice, _mFrameRing, captured);
			std::lock_guard<std::mutex> lock(_mQueueMutex);
			_mHasLastReadback = ok;
			if (ok)
			{
				captured.frameIndex = _mFrameCounter;
				_mLastReadback = std::move(captured);
			}
			else
			{
				_mLastReadback = {};
			}
		}
	}

	Rendering::FrameTimingRecord D3D12App::lastFrameTiming() const
	{
		return _mLastFrameTiming;
	}

	void D3D12App::initialize()
	{
		try
		{
			if (0 >= mClientWidth || 0 >= mClientHeight)
			{
				throw std::runtime_error("D3D12 client dimensions must be positive.");
			}

			if (!initMainWindow())
			{
				throw std::runtime_error("Failed to initialize D3D12 main window.");
			}

			const unsigned __int32 width = static_cast<unsigned __int32>(mClientWidth);
			const unsigned __int32 height = static_cast<unsigned __int32>(mClientHeight);

			if (!_mDevice.initialize(mhMainWnd, width, height))
			{
				throw std::runtime_error("Failed to initialize D3D12 device.");
			}

			if (!_mFrameRing.initialize(_mDevice.device(), Rendering::D3D12Device::BufferCount))
			{
				throw std::runtime_error("Failed to initialize D3D12 frame ring.");
			}

			if (!_mRenderer.initialize(_mDevice, _mFrameRing))
			{
				throw std::runtime_error("Failed to initialize D3D12 renderer.");
			}

			_mStopFlag.store(false);
			_mInitialized = true;
		}
		catch (...)
		{
			stopRendering();
			throw;
		}
	}

	bool D3D12App::initMainWindow()
	{
		if (nullptr == mhAppInst)
		{
			return false;
		}

		WNDCLASSEX wc{};
		wc.cbSize = sizeof(WNDCLASSEX);
		wc.style = CS_DBLCLKS | CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = D3D12AppMainWndProc;
		wc.cbClsExtra = 0;
		wc.cbWndExtra = 0;
		wc.hInstance = mhAppInst;
		wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
		wc.lpszMenuName = nullptr;
		wc.lpszClassName = L"D3D12MainWnd";
		wc.hIconSm = LoadIcon(nullptr, IDI_APPLICATION);

		if (!RegisterClassEx(&wc) && ERROR_CLASS_ALREADY_EXISTS != GetLastError())
		{
			return false;
		}

		RECT r = { 0, 0, mClientWidth, mClientHeight };
		AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
		const __int32 width = r.right - r.left;
		const __int32 height = r.bottom - r.top;

		mhMainWnd = CreateWindowEx(
			0,
			L"D3D12MainWnd",
			mMainWndCaption.c_str(),
			WS_OVERLAPPEDWINDOW,
			0, 0,
			width, height,
			nullptr,
			nullptr,
			mhAppInst,
			nullptr);

		if (nullptr == mhMainWnd)
		{
			return false;
		}

		ShowWindow(mhMainWnd, SW_SHOW);
		UpdateWindow(mhMainWnd);
		return true;
	}

	LRESULT D3D12App::msgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam)
	{
		switch (mMessage)
		{
		case WM_SIZE:
			if (_mInitialized)
			{
				mClientWidth = static_cast<__int32>(LOWORD(lParam));
				mClientHeight = static_cast<__int32>(HIWORD(lParam));
				onResize();
				return 0;
			}
			break;
		case WM_MOVE:
			// Skip App::msgProc's WM_MOVE -> onResize() call to avoid GPU-idle stalls when dragging the window.
			return DefWindowProc(hwnd, mMessage, wParam, lParam);
		default:
			break;
		}
		return App::msgProc(hwnd, mMessage, wParam, lParam);
	}

	void D3D12App::onResize()
	{
		if (!_mInitialized || !_mDevice.isInitialized() || _mStopFlag.load())
		{
			return;
		}

		if (0 >= mClientWidth || 0 >= mClientHeight)
		{
			return;
		}

		const unsigned __int32 width = static_cast<unsigned __int32>(mClientWidth);
		const unsigned __int32 height = static_cast<unsigned __int32>(mClientHeight);
		if (width == _mDevice.width() && height == _mDevice.height())
		{
			return;
		}

		if (!_mFrameRing.waitForGpuIdle(_mDevice.commandQueue()))
		{
			stopRendering();
			return;
		}

		if (!_mDevice.resize(width, height))
		{
			stopRendering();
			return;
		}
	}

	void D3D12App::update(const Framework::Timer& _TIMER)
	{
		// Subclasses override this for per-frame game logic.
	}

	void D3D12App::stopRendering()
	{
		_mStopFlag.store(true);
		_mHasFrameStartTime = false;
		clearPendingFrameData();
		_mFrameRing.shutdown(_mDevice.commandQueue());
		_mRenderer.shutdown();
		_mDevice.shutdown();
		_mInitialized = false;
	}

	const Rendering::D3D12AdapterInfo& D3D12App::adapterInfo() const
	{
		return _mDevice.adapterInfo();
	}

	bool D3D12App::isDebugLayerEnabled() const
	{
		return _mDevice.isDebugLayerEnabled();
	}

	bool D3D12App::hasInfoQueue() const
	{
		return _mDevice.hasInfoQueue();
	}

	std::optional<unsigned __int64> D3D12App::debugLayerErrorCount() const
	{
		return _mDevice.debugLayerErrorCount();
	}

	bool D3D12App::isInitialized() const
	{
		return _mInitialized;
	}

	Rendering::ReadbackRequestResult D3D12App::requestNextFrameReadback()
	{
		std::lock_guard<std::mutex> lock(_mQueueMutex);
		if (!_mInitialized.load() || _mStopFlag.load())
		{
			return Rendering::ReadbackRequestResult::Unavailable;
		}
		_mCaptureNextReadback = true;
		return Rendering::ReadbackRequestResult::Accepted;
	}

	bool D3D12App::takeLastReadback(Rendering::ReadbackImage& _OUT)
	{
		std::lock_guard<std::mutex> lock(_mQueueMutex);
		if (!_mHasLastReadback)
		{
			return false;
		}

		_OUT = std::move(_mLastReadback);
		_mLastReadback = {};
		_mHasLastReadback = false;
		return true;
	}

	void D3D12App::clearPendingFrameData()
	{
		std::lock_guard<std::mutex> lock(_mQueueMutex);
		std::queue<Rendering::RenderCommand2D>().swap(_mRenderingTargets);
		_mDebugTexts.clear();
		_mCaptureNextReadback = false;
		_mHasLastReadback = false;
		_mLastReadback = {};
	}

	void D3D12App::recordPresentFailure(Framework::TimePoint _START, __int32 _ERR)
	{
		const Framework::TimePoint failTime = Framework::Clock::now();
		_mLastFrameTiming = {};
		_mLastFrameTiming.frameIndex = _mFrameCounter;
		_mLastFrameTiming.frameStartTime = _START;
		_mLastFrameTiming.presentCallStartTime = failTime;
		_mLastFrameTiming.presentCallEndTime = failTime;
		_mLastFrameTiming.status = Rendering::FramePresentStatus::Failed;
		_mLastFrameTiming.errorCode = _ERR;
	}
} // namespace Isatronia::Windows
