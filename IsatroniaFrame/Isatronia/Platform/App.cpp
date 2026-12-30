//--------------------------------------------------------------------------------------
// File: App.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "App.h"

#include <chrono>
#include <stdexcept>
#include <thread>
#include <utility>

namespace Isatronia::Windows
{
	LRESULT CALLBACK AppMainWndProc(HWND _WINDOW, UINT _MSG, WPARAM _WPARAM, LPARAM _LPARAM)
	{
		App* const app = App::getApp();
		return nullptr != app ? app->msgProc(_WINDOW, _MSG, _WPARAM, _LPARAM)
			: DefWindowProc(_WINDOW, _MSG, _WPARAM, _LPARAM);
	}

	App* App::_mApp = nullptr;

	App::App(HINSTANCE _INSTANCE, std::unique_ptr<Rendering::IRenderBackend> _BACKEND)
		: _mFactory(_mMemory), _mhAppInst(_INSTANCE), _mContext(std::move(_BACKEND))
	{
		if (nullptr != _mApp)
		{
			throw std::logic_error("Only one application can own the message loop.");
		}
		_mApp = this;
	}

	App::~App()
	{
		shutdown();
		_mApp = nullptr;
	}

	void App::stopRendering() noexcept
	{
		_mContext.stop();
	}

	void App::shutdown() noexcept
	{
		_mDestroying = true;
		stopRendering();
		if (nullptr != _mhMainWnd && IsWindow(_mhMainWnd))
		{
			DestroyWindow(_mhMainWnd);
		}
		_mhMainWnd = nullptr;
		_mDestroying = false;
	}

	void App::initialize()
	{
		if (nullptr != _mhMainWnd)
		{
			throw std::logic_error("Application window already initialized.");
		}
		try
		{
			initMainWindow();
			_mContext.initialize(_mhMainWnd, static_cast<unsigned __int32>(mClientWidth),
				static_cast<unsigned __int32>(mClientHeight));
		}
		catch (...)
		{
			shutdown();
			throw;
		}
	}

	void App::initMainWindow()
	{
		if (nullptr == _mhAppInst || 0 >= mClientWidth || 0 >= mClientHeight)
		{
			throw std::runtime_error("Invalid main window instance or client dimensions.");
		}

		WNDCLASSEX wc{};
		wc.cbSize = sizeof(wc);
		wc.style = CS_DBLCLKS | CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = AppMainWndProc;
		wc.hInstance = _mhAppInst;
		wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
		wc.lpszClassName = L"IsatroniaMainWnd";
		wc.hIconSm = wc.hIcon;
		if (!RegisterClassEx(&wc) && ERROR_CLASS_ALREADY_EXISTS != GetLastError())
		{
			throw std::runtime_error("RegisterClassEx failed for the main window.");
		}

		constexpr DWORD style = WS_OVERLAPPEDWINDOW;
		RECT outer = { 0, 0, mClientWidth, mClientHeight };
		if (!AdjustWindowRect(&outer, style, FALSE))
		{
			throw std::runtime_error("AdjustWindowRect failed for the main window.");
		}
		_mhMainWnd = CreateWindowEx(0, wc.lpszClassName, mMainWndCaption.c_str(), style, 0, 0,
			outer.right - outer.left, outer.bottom - outer.top, nullptr, nullptr, _mhAppInst, nullptr);
		if (nullptr == _mhMainWnd)
		{
			throw std::runtime_error("CreateWindowEx failed for the main window.");
		}

		ShowWindow(_mhMainWnd, SW_SHOW);
		UpdateWindow(_mhMainWnd);
		RECT client{};
		if (!GetClientRect(_mhMainWnd, &client) || 0 >= client.right || 0 >= client.bottom)
		{
			throw std::runtime_error("Cannot obtain the main window client size.");
		}
		mClientWidth = client.right;
		mClientHeight = client.bottom;
	}

	LRESULT App::msgProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
	{
		switch (message)
		{
		case WM_ACTIVATE:
			setPaused(WA_INACTIVE == LOWORD(wParam));
			return 0;
		case WM_KEYDOWN:
			if (VK_ESCAPE == wParam)
			{
				PostQuitMessage(0);
			}
			else if (VK_F2 == wParam)
			{
				setPaused(!_mAppPaused);
			}
			return 0;
		case WM_PAINT:
		{
			PAINTSTRUCT ps{};
			BeginPaint(hwnd, &ps);
			EndPaint(hwnd, &ps);
			return 0;
		}
		case WM_SIZE:
			// Window creation and teardown may dispatch messages before the backend is ready.
			if (!_mDestroying && nullptr != _mContext.nativeWindowHandle())
			{
				const unsigned __int32 width = LOWORD(lParam);
				const unsigned __int32 height = HIWORD(lParam);
				if (0 != width && 0 != height)
				{
					mClientWidth = static_cast<__int32>(width);
					mClientHeight = static_cast<__int32>(height);
				}
				_mContext.resize(width, height);
			}
			return 0;
		case WM_CLOSE:
			stopRendering();
			break;
		case WM_DESTROY:
			if (!_mDestroying)
			{
				stopRendering();
				_mhMainWnd = nullptr;
				PostQuitMessage(0);
			}
			return 0;
		}
		return DefWindowProc(hwnd, message, wParam, lParam);
	}

	float App::getAspectRatio() const
	{
		return static_cast<float>(mClientWidth) / mClientHeight;
	}

	__int32 App::run()
	{
		if (nullptr == _mContext.nativeWindowHandle())
		{
			throw std::logic_error("Initialize the application before entering its message loop.");
		}
		MSG message{};
		bool smokeCompleted = false;
		const Framework::TimePoint loopStart = Framework::Clock::now();
		_mTimer.reset(loopStart);
		_mFramePacer.reset(loopStart);
		if (_mAppPaused)
		{
			_mTimer.stop(loopStart);
			_mFramePacer.pause(loopStart);
		}

		while (WM_QUIT != message.message)
		{
			if (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&message);
				DispatchMessage(&message);
				continue;
			}
			if (_mAppPaused)
			{
				Sleep(10);
				continue;
			}
			const Framework::TimePoint now = Framework::Clock::now();
			if (_mFramePacer.tryConsumeFrame(now))
			{
				_mTimer.frameBegin(now);
				update(_mTimer);
				_mTimer.sign(now);
				if (mSmokeTest)
				{
					smokeCompleted = true;
					PostQuitMessage(0);
				}
			}
			else if (std::chrono::milliseconds(2) < _mFramePacer.timeUntilNextFrame(now))
			{
				Sleep(1);
			}
			else
			{
				std::this_thread::yield();
			}
		}
		if (mSmokeTest && !smokeCompleted)
		{
			throw std::runtime_error("Smoke test ended before the first frame.");
		}
		return 0;
	}

	void App::update(const Framework::Timer& _TIMER)
	{
		_mContext.beginFrame();
		draw(_TIMER);
		_mContext.present();
		_mContext.endFrame();
	}

	void App::setFrameRate(unsigned __int32 _FPS)
	{
		_mFramePacer.setTargetFrameRate(_FPS);
	}

	unsigned __int32 App::getFrameRate() const
	{
		return _mFramePacer.targetFrameRate();
	}

	const FramePacer& App::getFramePacer() const
	{
		return _mFramePacer;
	}

	void App::setPaused(bool paused)
	{
		if (_mAppPaused == paused)
		{
			return;
		}
		const Framework::TimePoint now = Framework::Clock::now();
		_mAppPaused = paused;
		if (_mAppPaused)
		{
			_mTimer.stop(now);
			_mFramePacer.pause(now);
		}
		else
		{
			_mTimer.start(now);
			_mFramePacer.resume(now);
		}
	}
}
