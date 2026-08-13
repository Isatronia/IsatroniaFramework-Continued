//--------------------------------------------------------------------------------------
// File: App.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "App.h"



namespace Isatronia::Windows
{
	LRESULT CALLBACK
		AppMainWndProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam)
	{
		// Forward hwnd on because we can get messages (e.g., WM_CREATE)
		// before CreateWindow returns, and thus before mhMainWnd is valid.
		return App::getApp()->msgProc(hwnd, mMessage, wParam, lParam);
	}

	App* App::mApp = nullptr;

	App::App(HINSTANCE hInstance)
	{
		mhAppInst = hInstance;
		mhMainWnd = NULL;

		// member Init
		mAppPaused = false;
		mMinimized = false;
		mMaximized = false;
		mResizeing = false;

		mMainWndCaption = WINDOW_CAPTION;
		mClientWidth = CLIENT_WIDTH;
		mClientHeight = CLIENT_HEIGHT;
		mClientBPP = CLIENT_BPP;
		mFrameGap = static_cast<__int32>( 1000 / CLIENT_FRAMERATE );
		mSmokeTest = false;
		mRenderingContext = nullptr;
		assert(nullptr == mApp);
		mApp = this;
		return;
	}

	App::~App()
	{
		return;
	}

	LRESULT App::msgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam)
	{
		// TODO: 在此处添加实现代码.
		switch ( mMessage )
		{
		case WM_ACTIVATE:
			if ( LOWORD(wParam) == WA_INACTIVE )
			{
				// when the Window is inactive, pause the game.
				mAppPaused = true;
				mTimer.stop();
			}
			else
			{
				mAppPaused = false;
				mTimer.start();
			}
			return 0;
			break;
		case WM_COMMAND:
		{
		}
		break;
		case WM_KEYDOWN:
			switch ( wParam )
			{
			case VK_ESCAPE:
				PostQuitMessage(0);
				break;
			case VK_F2:
				mAppPaused = !mAppPaused;
				break;
			default:
				break;
			}
			break;
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hwnd, &ps);
			// TODO: 在此处添加使用 hdc 的任何绘图代码...
			EndPaint(hwnd, &ps);
		}
		break;
		case WM_MOVE:
		{
			onResize();
		}
		break;
		case WM_DESTROY:
			PostQuitMessage(0);
			break;
		default:
			return DefWindowProc(hwnd, mMessage, wParam, lParam);
		}
		return 0;
	}

	App* App::getApp()
	{
		// TODO: 在此处添加实现代码.
		return mApp;
	}

	HINSTANCE App::getAppInst()
	{
		// TODO: 在此处添加实现代码.
		return mhAppInst;
	}

	HWND App::getMainWnd()
	{
		// TODO: 在此处添加实现代码.
		return mhMainWnd;
	}

	float App::getAspectRatio()
	{
		// TODO: 在此处添加实现代码.
		return (float) mClientWidth / mClientHeight;
	}

	void App::setSmokeTest(bool enabled)
	{
		mSmokeTest = enabled;
	}

	__int32 App::run()
	{
		// TODO: 在此处添加实现代码.
		MSG mMessage = { 0 };
		bool frameRendered = false;

		mTimer.reset();

		ULONGLONG t1 = GetTickCount64(), t2 = GetTickCount64();

		while ( mMessage.message != WM_QUIT )
		{
			// If there are Window messages then process them.
			if ( PeekMessage(&mMessage, 0, 0, 0, PM_REMOVE) )
			{
				TranslateMessage(&mMessage);
				DispatchMessage(&mMessage);
			}
			// Otherwise, do animation/game stuff.
			else
			{
				t1 = GetTickCount64();
				if ( t1 - t2 > mFrameGap )
				{
					if ( !mAppPaused )
					{
						update(mTimer);
						frameRendered = true;
					}
					else
					{
						Sleep(10);
					}
					t2 = GetTickCount64();
				}

				if ( mSmokeTest && frameRendered )
				{
					PostQuitMessage(0);
					frameRendered = false;
				}
			}
		}

		return 0;
	}

	void App::initialize()
	{
		if ( !initMainWindow() )
		{
			MessageBoxA(0, "InitWindow Failed.", "", MB_OK);
			throw( std::runtime_error("InitWindow Failed.") );
			return;
		}
		onResize();

		return;
	}

	void App::onResize()
	{
		if ( nullptr != mhMainWnd )
		{
			GetWindowRect(mhMainWnd, &mClientRect);
		}
		return;
	}

	void App::update(const Framework::Timer& Timer)
	{

	}

	//void App::draw(const UvcTimer& Timer)
	//{
	//	// TODO: 在此处添加实现代码.
	//}



	void App::setFrameRate(__int32 framerate)
	{
		mFrameGap = static_cast<__int32>( 1000 / framerate );
	}

	__int32 App::getFrameRate()
	{
		return static_cast<__int32>( 1000 / mFrameGap );
	}

	bool App::initMainWindow()
	{
		// TODO: 在此处添加实现代码.
		WNDCLASSEX wc;
		if ( nullptr == mhAppInst )
		{
			MessageBoxW(0, L"Null instance.", 0, MB_OK);
			return false;
		}

		memset(&wc, 0, sizeof(wc));

		wc.cbSize = sizeof(WNDCLASSEX);
		wc.style = CS_DBLCLKS | CS_OWNDC |
			CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = AppMainWndProc;
		wc.cbClsExtra = 0;
		wc.cbWndExtra = 0;
		wc.hInstance = mhAppInst;
		wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = NULL;
		wc.lpszMenuName = NULL;
		wc.lpszClassName = L"MainWnd";
		wc.hIconSm = LoadIcon(NULL, IDI_APPLICATION);

		if ( !RegisterClassEx(&wc) )
		{
			MessageBoxW(0, L"RegisterClass Failed.", 0, MB_OK);
			return false;
		}

		RECT r = { 0,0,mClientWidth, mClientHeight };
		AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, false);
		__int32 width = r.right - r.left;
		__int32 height = r.bottom - r.top;

		if ( !( mhMainWnd = CreateWindowEx(

			NULL,														// extrened style
			L"MainWnd",													// class
			mMainWndCaption.c_str(),									//title
			WS_OVERLAPPEDWINDOW,										// windows style //| WS_VISIBLE
			0,															// initial x, y
			0,
			mClientWidth,												// initial width, height
			mClientHeight,
			NULL,														// handle to parent
			NULL,														// handle to menu
			mhAppInst,													// instance of this application
			NULL
		) ) )
		{
			MessageBoxW(0, L"CreateWindow Failed.", 0, MB_OK);
			return false;
		}

		ShowWindow(mhMainWnd, SW_SHOW);
		UpdateWindow(mhMainWnd);

		return true;
	}

	bool App::createCommandObjects()
	{
		// TODO: 在此处添加实现代码.
		return true;
	}

	void App::flushCommandQueue()
	{
		// TODO: 在此处添加实现代码.
	}

}
