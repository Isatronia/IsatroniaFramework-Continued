//--------------------------------------------------------------------------------------
// File: DDApp.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "DDApp.h"
#include <thread>
#undef min
#include <algorithm>

//#include "../../libs/dxerr.h"
#include "RGBInfo.h"
#include "Macro.h"

namespace Isatronia::Windows
{
	using Isatronia::Resource::RGBInfo;
	using Isatronia::Resource::RGBAInfo;
	using namespace Isatronia::Exception;
	namespace Rendering = Isatronia::Rendering;

	template<typename T>
	void InitializeWithZero(T& obj)
	{
		memset(&obj, 0, sizeof(obj));
		return;
	}

	LRESULT CALLBACK
		DDAppMainWndProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam)
	{
		// Forward hwnd on because we can get messages (e.g., WM_CREATE)
		// before CreateWindow returns, and thus before mhMainWnd is valid.
		return DDApp::GetApp()->MsgProc(hwnd, mMessage, wParam, lParam);
	}

	DDApp::DDApp(HINSTANCE hInstance) : App(hInstance)
	{
		// directX Init
		mDD7 = nullptr;
		mlpDDSurefacePrimary = nullptr;
		mlpDDSurefaceBackBuffer = nullptr;
		mlpDDClipper = nullptr;

		mFullScreenState = false;

		memset(&mDDSD, 0, sizeof(mDDSD));
		memset(&mDDPF, 0, sizeof(mDDPF));

		mClientRect = { 0 };
		mCurBackBuffer = 1;
		mSurfaceBPP = 0;
		mFrameLocked = false;
		mRenderingContext = this;
	}

	DDApp::~DDApp()
	{
		memset(&mDDSD, 0, sizeof(mDDSD));
		ReleaseCOM(mlpDDClipper);
		ReleaseCOM(mlpDDSurefaceBackBuffer);
		ReleaseCOM(mlpDDSurefacePrimary);
		ReleaseCOM(mDD7);
		return;
	}

	void DDApp::Update(const Timer& Timer)
	{
		beginFrame();
		Draw(Timer);
		present();
		endFrame();
	}

	void DDApp::beginFrame()
	{
		mFrameLocked = false;
		if ( mlpDDSurefacePrimary == nullptr )
		{
			return;
		}

		memset(&mDDSD, 0, sizeof(mDDSD));
		mDDSD.dwSize = sizeof(mDDSD);
		if ( FAILED(mlpDDSurefacePrimary->Lock(NULL, &mDDSD,
			DDLOCK_SURFACEMEMORYPTR | DDLOCK_WAIT,
			NULL)) )
		{
			return;
		}
		mFrameLocked = true;
	}

	void DDApp::endFrame()
	{
		if ( !mFrameLocked )
		{
			mDebugTexts.clear();
			return;
		}

		if ( FAILED(mlpDDSurefacePrimary->Unlock(NULL)) )
		{
			MessageBoxA(mhMainWnd, "Unlock Falied", "Error", MB_OK);
			PostQuitMessage(0);
			mFrameLocked = false;
			mDebugTexts.clear();
			return;
		}
		mFrameLocked = false;

		RECT destRect = { 0, 0, mClientWidth, mClientHeight };
		RECT srcRect = destRect;
		if ( mFullScreenState )
		{
			if ( FAILED(mlpDDSurefacePrimary->Flip(NULL, DDFLIP_WAIT)) )
			{
				MessageBoxA(NULL, "Flip blocked", "Error", MB_OK);
			}
		}
		else
		{
			if ( FAILED(mlpDDSurefacePrimary->Blt(&destRect, mlpDDSurefaceBackBuffer, &srcRect, DDBLT_WAIT, NULL)) )
			{
				__POSTERR("Blt Failed");
				PostQuitMessage(0);
			}
		}

		if ( !mDebugTexts.empty() )
		{
			HDC hdc = nullptr;
			if ( SUCCEEDED(mlpDDSurefacePrimary->GetDC(&hdc)) )
			{
				const COLORREF oldFcol = SetTextColor(hdc, RGB(255, 255, 255));
				const COLORREF oldBcol = SetBkColor(hdc, RGB(0, 0, 0));
				const int oldTmode = SetBkMode(hdc, TRANSPARENT);
				for ( const auto& entry : mDebugTexts )
				{
					TextOutW(hdc, entry.x, entry.y, entry.text.c_str(), static_cast<int>( entry.text.size() ));
				}
				SetTextColor(hdc, oldFcol);
				SetBkColor(hdc, oldBcol);
				SetBkMode(hdc, oldTmode);
				mlpDDSurefacePrimary->ReleaseDC(hdc);
			}
		}
		mDebugTexts.clear();
	}

	void DDApp::drawDebugText(int x, int y, const std::wstring& text)
	{
		mDebugTexts.push_back({ x, y, text });
	}

	LPDIRECTDRAWCLIPPER DDApp::DDrawAttachClipper()
	{
		// init index and Clipper
		size_t index = 0;
		size_t nCnt = mClipperRECTQue.size();
		LPDIRECTDRAWCLIPPER lpddClipper = nullptr;
		LPRGNDATA region_data = nullptr;

		if ( mClipperRECTQue.size() == 0 )
		{
			mClipperRECTQue.push({ 0 ,0, mClientWidth, mClientHeight });
		}

		// Attach Clipper
		DXInit_s(
			mDD7->CreateClipper(0, &lpddClipper, NULL),
			"Clipper Attach falied");

		// fill RGNDATA
		// first allocate memory
		region_data = (LPRGNDATA)
			malloc(sizeof(RGNDATAHEADER) +
				( mClipperRECTQue.size() * sizeof(RECT) ));

		// then Fill Rects
		for ( index = 0; index < mClipperRECTQue.size(); index++ )
		{
			memcpy(region_data->Buffer + index, &mClipperRECTQue.front(), sizeof(RECT));
			mClipperRECTQue.push(mClipperRECTQue.front());
			mClipperRECTQue.pop();
		}

		// set up header
		region_data->rdh.dwSize = sizeof(RGNDATAHEADER);
		region_data->rdh.iType = RDH_RECTANGLES;
		region_data->rdh.nCount = (DWORD) mClipperRECTQue.size();
		region_data->rdh.nRgnSize = (DWORD) mClipperRECTQue.size() * sizeof(RECT);
		region_data->rdh.rcBound.left = 64000;
		region_data->rdh.rcBound.top = 64000;
		region_data->rdh.rcBound.right = -64000;
		region_data->rdh.rcBound.bottom = -64000;

		//find bounds of all Clipping regions
		for ( index = 0; index < nCnt; index++ )
		{
			//left
			if ( mClipperRECTQue.front().left < region_data->rdh.rcBound.left )
			{
				region_data->rdh.rcBound.left = mClipperRECTQue.front().left;
			}
			//right
			if ( mClipperRECTQue.front().right > region_data->rdh.rcBound.right )
			{
				region_data->rdh.rcBound.right = mClipperRECTQue.front().right;
			}
			//top
			if ( mClipperRECTQue.front().top < region_data->rdh.rcBound.top )
			{
				region_data->rdh.rcBound.top = mClipperRECTQue.front().top;
			}
			//bottom
			if ( mClipperRECTQue.front().bottom > region_data->rdh.rcBound.bottom )
			{
				region_data->rdh.rcBound.bottom = mClipperRECTQue.front().bottom;
			}
		}

		// now we computed the bounding region and set up the data
		// now, let's set the clipping list.
		if ( FAILED(lpddClipper->SetClipList(region_data, NULL)) )
		{
			free(region_data);
			__POSTERR("SetClipList Failed");
			return NULL;
		}

		if ( FAILED(mlpDDSurefacePrimary->SetClipper(lpddClipper)) )
		{
			free(region_data);
			__POSTERR("BkBuffer SetClipper failed");
			return NULL;
		}

		return lpddClipper;
	}

	bool DDApp::InitDDraw()
	{
		// TODO: 在此处添加实现代码

		if ( FAILED(DirectDrawCreateEx(NULL, (void**) &mDD7, IID_IDirectDraw7, NULL)) )
		{
			MessageBoxW(0, L"DD Creat Failed.", 0, MB_OK);
			return false;
		}

		if ( mFullScreenState == true )
		{
			if ( FAILED(mDD7->SetCooperativeLevel(
				mhMainWnd,
				DDSCL_FULLSCREEN | DDSCL_ALLOWMODEX | DDSCL_EXCLUSIVE | DDSCL_ALLOWREBOOT)) )
			{
				MessageBoxA(0, "Set Coop Level Failed.", 0, MB_OK);
				return false;
			}
		}
		else
		{
			DXInit_s(
				mDD7->SetCooperativeLevel(mhMainWnd, DDSCL_NORMAL),
				"Set Coop Level Failed.");
		}

		DXInit_s(
			mDD7->SetDisplayMode(mClientWidth, mClientHeight, mClientBPP, 0, 0),
			"SetDisplayMode Error"
		);

		if ( !( CreatSwapChain() ) )
		{
			return false;
		}

		if ( !( DDrawAttachClipper() ) )
		{
			__POSTERR("Attach Clipper Failed");
			return false;
		}
		InitializeDrawStrategies();
		return true;
	}

	void DDApp::InitializeDrawStrategies()
	{
		m_drawStrategies = {
		{Rendering::ScaleMode::Fixed,   FixedModeCalculator},
		{Rendering::ScaleMode::Stretch, StretchModeCalculator},
		{Rendering::ScaleMode::Repeat,  RepeatModeCalculator}
		};
	}

	bool DDApp::CreatSwapChain()
	{
		if ( !mFullScreenState )
		{
			memset(&mDDSD, 0, sizeof(mDDSD));
			mDDSD.dwSize = sizeof(mDDSD);
			mDDSD.dwFlags = DDSD_CAPS;
			mDDSD.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;

			DXInit_s(
				mDD7->CreateSurface(&mDDSD, &mlpDDSurefacePrimary, NULL),
				"Primary Surface Creat Failed");

			memset(&mDDSD, 0, sizeof(mDDSD));
			mDDSD.dwSize = sizeof(mDDSD);
			mDDSD.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_CKSRCBLT;

			mDDSD.dwHeight = mClientHeight;
			mDDSD.dwWidth = mClientWidth;

			DXInit_s(
				mDD7->CreateSurface(&mDDSD, &mlpDDSurefaceBackBuffer, NULL),
				"Back Buffer Surface Creat Failed"
			);

			return true;
		}

		memset(&mDDSD, 0, sizeof(mDDSD));
		mDDSD.dwSize = sizeof(mDDSD);
		mDDSD.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
		mDDSD.dwBackBufferCount = 1;
		mDDSD.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_COMPLEX | DDSCAPS_FLIP;

		HRESULT debug = 0;

		if ( FAILED(debug = mDD7->CreateSurface(&mDDSD, &mlpDDSurefacePrimary, NULL)) )
		{
			__POSTERR("Primery Surface Creat Failed");
			return false;
		}

		mDDSD.ddsCaps.dwCaps = DDSCAPS_BACKBUFFER;

		DXInit_s(
			mlpDDSurefacePrimary->GetAttachedSurface(&mDDSD.ddsCaps, &mlpDDSurefaceBackBuffer),
			"Back Buffer Surface Creat Failed"
		);

		return true;
	}

	// PlotPixel -- plot pixel on a Surface
	// if is 8-bit deepth, only write in r.
	void DDApp::PlotPixel(DDSURFACEDESC2& ddsd, int x, int y, int r, int g, int b, int a)
	{
		if ( ddsd.lpSurface == nullptr )	return;
		if ( y <= 0 )						return;
		if ( x <= 0 )						return;
		if ( (DWORD) y > ddsd.dwHeight )	return;
		if ( (DWORD) x > ddsd.dwWidth )		return;
		if ( r < 0 )						return;

		// No Green ploted, lmao
		if ( r == 0 && g == 255 && b == 0 ) return;

		UCHAR	pixelFor16BIT = 0;
		UINT	pixelFor32Bit = 0;

		UCHAR* buffer = (UCHAR*) ddsd.lpSurface;
		USHORT* bufferFor16bit = (USHORT*) ddsd.lpSurface;
		UINT* bufferFor32bit = (UINT*) ddsd.lpSurface;

		switch ( mDDPF.dwRGBBitCount )
		{
			// __RGB16BIT555 mode:
		case 15:
		{
			pixelFor16BIT = __RGB16BIT555(r, g, b);
			bufferFor16bit[x + ( y * (int) ( ddsd.lPitch >> 1 ) )] = pixelFor16BIT;
		}
		break;
		// __RGB16BIT565 mode
		case 16:
		{
			pixelFor16BIT = __RGB16BIT565(r, g, b);
			bufferFor16bit[x + ( y * (int) ( ddsd.lPitch >> 1 ) )] = pixelFor16BIT;
		}
		break;
		// __RGB24BIT mode
		case 24:
		{
			pixelFor32Bit = __RGB32BIT(0, r, g, b);
			bufferFor32bit[x + ( y * (int) ( ddsd.lPitch >> 2 ) )] = pixelFor32Bit;
		}
		break;
		// __RGB32BIT mode
		case 32:
		{
			pixelFor32Bit = __RGB32BIT(a, r, g, b);
			bufferFor32bit[x + ( y * (int) ( ddsd.lPitch >> 2 ) )] = pixelFor32Bit;
		}
		break;
		default:
			break;
		}

		// no Dangling Pointer!
		buffer = nullptr;
		bufferFor16bit = nullptr;
		bufferFor32bit = nullptr;
		return;
	}

	void DDApp::renderTargetWithTiling(const Rendering::RenderCommand2D& target)
	{
		const auto& destRect = (target.scaleMode == Rendering::ScaleMode::Fixed) ? target.image->getTargetRect(target.destination.left, target.destination.top) : target.destination;
		const auto srcRect = target.image->getImageRect();

		// 计算分块参数
		constexpr int TileHeight = 64;  // 根据CPU缓存行调整（64-256px）
		const int totalHeight = destRect.bottom - destRect.top;
		const int numTiles = ( totalHeight + TileHeight - 1 ) / TileHeight;

		std::vector<std::jthread> workers;
		workers.reserve(numTiles);

		// 比例系数计算（浮点运算前置）
		const float scaleY = static_cast<float>( srcRect.bottom ) / totalHeight;

		for ( int i = 0; i < numTiles; ++i )
		{
			// 目标区域分块
			const int tileTop = destRect.top + i * TileHeight;
			const int tileBottom = std::min(tileTop + TileHeight, static_cast<int>( destRect.bottom ));
			const RECT tileDest = {
				destRect.left,
				tileTop,
				destRect.right,
				tileBottom
			};

			// 对应源区域计算
			const int srcTop = srcRect.top + static_cast<int>( i * TileHeight * scaleY );
			const int srcBottom = std::min(
				srcTop + static_cast<int>( ( tileBottom - tileTop ) * scaleY ),
				static_cast<int>( srcRect.bottom )
			);
			const RECT tileSrc = {
				srcRect.left,
				srcTop,
				srcRect.right,
				srcBottom
			};

			workers.emplace_back([this, &target, tileSrc, tileDest]
			{
				// 需要确认DrawImageToDDSurface线程安全
				DrawImageToDDSurface(
					*target.image,
					mDDSD,  // 假设ddsd是类成员
					tileSrc,
					tileDest,
					target.scaleMode
				);
			});
		}
	}

	void DDApp::submitRenderTask(Isatronia::Rendering::RenderCommand2D&& _RT)
	{
		{
			std::lock_guard lock(mQueueMutex);
			mRenderingTargets.push(std::move(_RT));
		}
		return;
	}

	void DDApp::startRendering()
	{
		if ( mDDSD.lpSurface == nullptr )
		{
			return;
		}

		while ( !mRenderingTargets.empty() )
		{
			Rendering::RenderCommand2D target;
			{
				std::unique_lock lock(mQueueMutex);

				if ( mStopFlag ) return;
				if ( mRenderingTargets.empty() ) return;

				target = mRenderingTargets.front();
				mRenderingTargets.pop();
			}

			// 执行实际渲染（带水平分块）
			renderTargetWithTiling(target);
		}
		return;
	}

	void DDApp::stopRendering()
	{
		mStopFlag.store(true);
	}

	int DDApp::DrawImageToDDSurface(Image& ubmp, DDSURFACEDESC2 ddsd, const RECT SrcRect, const RECT DestRect, Rendering::ScaleMode drawMode)
	{
		using Isatronia::Resource::RGBAInfo;

		if ( m_drawStrategies.empty() )
		{
			InitializeDrawStrategies();
		}

		auto it = m_drawStrategies.find(drawMode);
		if ( it == m_drawStrategies.end() )
		{
			drawMode = Rendering::ScaleMode::Fixed;
			it = m_drawStrategies.find(drawMode);
		}
		const auto& calculator = it->second;

		for ( int y = DestRect.top; y < DestRect.bottom; y++ )
		{
			for ( int x = DestRect.left; x < DestRect.right; x++ )
			{
				auto [srcX, srcY] = calculator(x, y, SrcRect, DestRect);
				if ( srcX < SrcRect.left || srcX >= SrcRect.right ||
					srcY < SrcRect.top || srcY >= SrcRect.bottom )
				{
					continue;  // 跳过越界像素
				}
				auto col = ubmp.getPixelRGBA(srcX, srcY);
				PlotPixel(ddsd, x, y, col.r, col.g, col.b, col.a);
			}
		}

		return 1;
	}

	RGBInfo DDApp::GetPixelRGB(int x, int y) const
	{
		RGBInfo col = RGBInfo();
		UCHAR* buffer = (UCHAR*) mDDSD.lpSurface;

		DWORD addr = 0;

		switch ( mDDPF.dwRGBBitCount )
		{
		case 24:
			addr = ( x + x + x ) + ( y * mDDSD.lPitch );
			col.b = buffer[addr + 0];
			col.g = buffer[addr + 1];
			col.r = buffer[addr + 2];
			break;
		case 32:
			addr = ( x + x + x + x ) + ( y * mDDSD.lPitch );
			col.b = buffer[addr + 0];
			col.g = buffer[addr + 1];
			col.r = buffer[addr + 2];
			break;
		default:
			break;
		}
		return col;
	}

	void DDApp::OnResize()
	{
		if ( mhMainWnd != nullptr )
		{
			GetWindowRect(mhMainWnd, &mClientRect);
		}
		if ( mlpDDSurefacePrimary != nullptr )
		{
			memset(&mDDPF, 0, sizeof(mDDPF));
			mDDPF.dwSize = sizeof(mDDPF);
			mlpDDSurefacePrimary->GetPixelFormat(&mDDPF);
		}
		return;
	}

	void DDApp::Initialize()
	{
		// TODO:
		if ( !InitMainWindow() )
		{
			MessageBoxA(0, "InitWindow Failed.", "", MB_OK);
			throw( std::runtime_error("InitWindow Failed.") );
			return;
		}

		if ( !InitDDraw() )
		{
			MessageBoxA(0, "InitDD Failed.", "", MB_OK);
			return;
		}

		OnResize();

		return;
	}

	bool DDApp::InitMainWindow()
	{
		// TODO: 在此处添加实现代码
		WNDCLASSEX wc;
		if ( mhAppInst == nullptr )
		{
			MessageBoxW(0, L"Null instance.", 0, MB_OK);
			return false;
		}

		memset(&wc, 0, sizeof(wc));

		wc.cbSize = sizeof(WNDCLASSEX);
		wc.style = CS_DBLCLKS | CS_OWNDC |
			CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = DDAppMainWndProc;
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
		int width = r.right - r.left;
		int height = r.bottom - r.top;

		if ( !( mhMainWnd = CreateWindowEx(

			NULL,														// extrened style
			L"MainWnd",													// class
			( mFullScreenState ? NULL : mMainWndCaption.c_str() ),		//title
			( mFullScreenState ? WS_POPUPWINDOW : WS_OVERLAPPEDWINDOW ),	// windows style //| WS_VISIBLE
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

	// 固定绘图策略
	std::pair<int, int> FixedModeCalculator(int dstX, int dstY,
		const RECT& srcRect, const RECT& dstRect)
	{
		// 直接使用源图坐标（需边界检查）
		int srcX = srcRect.left + ( dstX - dstRect.left );
		int srcY = srcRect.top + ( dstY - dstRect.top );
		return { srcX, srcY };
	}

	// 拉伸绘图策略
	std::pair<int, int> StretchModeCalculator(int dstX, int dstY,
		const RECT& srcRect, const RECT& dstRect)
	{
		// 计算缩放比例
		float scaleX = static_cast<float>( srcRect.right - srcRect.left ) /
			( dstRect.right - dstRect.left );
		float scaleY = static_cast<float>( srcRect.bottom - srcRect.top ) /
			( dstRect.bottom - dstRect.top );

		int srcX = srcRect.left + static_cast<int>( ( dstX - dstRect.left ) * scaleX );
		int srcY = srcRect.top + static_cast<int>( ( dstY - dstRect.top ) * scaleY );
		return { srcX, srcY };
	}

	// 重复绘图策略
	std::pair<int, int> RepeatModeCalculator(int dstX, int dstY,
		const RECT& srcRect, const RECT& dstRect)
	{
		// 取模实现重复
		int srcWidth = srcRect.right - srcRect.left;
		int srcHeight = srcRect.bottom - srcRect.top;
		
		int srcX = srcWidth ? srcRect.left + ( ( dstX - dstRect.left ) % srcWidth ) : srcRect.left;
		int srcY = srcHeight ? srcRect.top + ( ( dstY - dstRect.top ) % srcHeight ) : srcRect.top;
		return { srcX, srcY };
	}
}// end namespace
