//--------------------------------------------------------------------------------------
// File: D3D12App.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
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

	D3D12App::D3D12App(HINSTANCE _INSTANCE)
		: D3D12App(_INSTANCE, std::make_unique<Rendering::D3D12Backend>())
	{
	}

	D3D12App::D3D12App(HINSTANCE _INSTANCE, std::unique_ptr<Rendering::D3D12Backend> _BACKEND)
		: App(_INSTANCE), _mBackend(*_BACKEND), _mContext(std::move(_BACKEND))
	{
		mRenderingContext = &_mContext;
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

			_mContext.initialize(mhMainWnd, width, height);
		}
		catch (...)
		{
			stopRendering();
			if (nullptr != mhMainWnd && IsWindow(mhMainWnd))
			{
				mDestroying = true;
				DestroyWindow(mhMainWnd);
				mhMainWnd = nullptr;
				mDestroying = false;
			}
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
			if (isInitialized())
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
		if (0 <= mClientWidth && 0 <= mClientHeight)
		{
			_mContext.resize(static_cast<unsigned __int32>(mClientWidth), static_cast<unsigned __int32>(mClientHeight));
		}
	}

	void D3D12App::update(const Framework::Timer&)
	{
	}
}
