//--------------------------------------------------------------------------------------
// File: DDApp.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "DDApp.h"
#include "../Rendering/DDBackend.h"

#include <stdexcept>

namespace Isatronia::Windows
{
	LRESULT CALLBACK DDAppMainWndProc(HWND _WINDOW, UINT _MSG, WPARAM _WPARAM, LPARAM _LPARAM)
	{
		App* const app = App::getApp();
		return nullptr != app ? app->msgProc(_WINDOW, _MSG, _WPARAM, _LPARAM)
			: DefWindowProc(_WINDOW, _MSG, _WPARAM, _LPARAM);
	}

	DDApp::DDApp(HINSTANCE _INSTANCE)
		: DDApp(_INSTANCE, std::make_unique<Rendering::DDBackend>())
	{
	}

	DDApp::DDApp(HINSTANCE _INSTANCE, std::unique_ptr<Rendering::IRenderBackend> _BACKEND)
		: App(_INSTANCE), _mContext(std::move(_BACKEND))
	{
		mRenderingContext = &_mContext;
	}

	void DDApp::update(const Framework::Timer& _TIMER)
	{
		beginFrame();
		draw(_TIMER);
		present();
		endFrame();
	}

	void DDApp::onResize()
	{
		if (nullptr != _mContext.nativeWindowHandle() && 0 < mClientWidth && 0 < mClientHeight)
		{
			_mContext.resize(static_cast<unsigned __int32>(mClientWidth), static_cast<unsigned __int32>(mClientHeight));
		}
	}

	void DDApp::initialize()
	{
		if (0 >= mClientWidth || 0 >= mClientHeight)
		{
			throw std::runtime_error("DirectDraw client dimensions must be positive.");
		}
		if (!initMainWindow())
		{
			throw std::runtime_error("Failed to initialize DirectDraw main window.");
		}
		try
		{
			_mContext.initialize(mhMainWnd, static_cast<unsigned __int32>(mClientWidth),
				static_cast<unsigned __int32>(mClientHeight));
		}
		catch (...)
		{
			mDestroying = true;
			DestroyWindow(mhMainWnd);
			mhMainWnd = nullptr;
			mDestroying = false;
			throw;
		}
	}

	bool DDApp::initMainWindow()
	{
		if (nullptr == mhAppInst)
		{
			return false;
		}
		WNDCLASSEX wc{};
		wc.cbSize = sizeof(wc);
		wc.style = CS_DBLCLKS | CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = DDAppMainWndProc;
		wc.hInstance = mhAppInst;
		wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.lpszClassName = L"MainWnd";
		wc.hIconSm = LoadIcon(nullptr, IDI_APPLICATION);
		if (!RegisterClassEx(&wc) && ERROR_CLASS_ALREADY_EXISTS != GetLastError())
		{
			return false;
		}

		// Preserve the original outer window size until both hosts share App.
		mhMainWnd = CreateWindowEx(0, wc.lpszClassName, mMainWndCaption.c_str(), WS_OVERLAPPEDWINDOW,
			0, 0, mClientWidth, mClientHeight, nullptr, nullptr, mhAppInst, nullptr);
		if (nullptr == mhMainWnd)
		{
			return false;
		}
		ShowWindow(mhMainWnd, SW_SHOW);
		UpdateWindow(mhMainWnd);
		return true;
	}
}
