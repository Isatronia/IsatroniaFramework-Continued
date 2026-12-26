//--------------------------------------------------------------------------------------
// File: D3D12Parity.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Hardware Direct2D vs Direct3D 12 parity proof covering scaling modes, draw order,
// intentional straight-alpha fix, debug text, resize/recovery (+ Debug Layer), and
// 10-frame host software timing statistics.
//--------------------------------------------------------------------------------------
#include <Windows.h>
#include <dwmapi.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../IsatroniaFrame/Isatronia/Platform/D2DApp.h"
#include "../IsatroniaFrame/Isatronia/Platform/D3D12App.h"
#include "../IsatroniaFrame/Isatronia/Rendering/D3D12Renderer.h"
#include "../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h"
#include "../IsatroniaFrame/Isatronia/Resource/Image.h"
#include "../IsatroniaFrame/Isatronia/Resource/ImageInfo.h"

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "dwmapi.lib")

#define __PARITY_CHECK(condition, message) \
	do \
	{ \
		if (!(condition)) \
		{ \
			std::cout << "[FAIL] " << (message) << " (line " << __LINE__ << ")" << std::endl; \
			return false; \
		} \
	} while (false)

namespace
{
	namespace Framework = Isatronia::Framework;
	namespace Rendering = Isatronia::Rendering;
	namespace Resource = Isatronia::Resource;
	namespace Windows = Isatronia::Windows;

#ifdef PW_CLIENTONLY
	constexpr UINT kPwClientOnly = PW_CLIENTONLY;
#else
	constexpr UINT kPwClientOnly = 0x00000001u;
#endif

#ifdef PW_RENDERFULLCONTENT
	constexpr UINT kPwRenderFullContent = PW_RENDERFULLCONTENT;
#else
	constexpr UINT kPwRenderFullContent = 0x00000002u;
#endif

	constexpr unsigned __int32 kBaseWidth = 256;
	constexpr unsigned __int32 kBaseHeight = 192;
	constexpr unsigned __int32 kResizeWidth = 320;
	constexpr unsigned __int32 kResizeHeight = 224;
	constexpr __int32 kTimingFrameCount = 10;

	struct PixelRgba
	{
		unsigned __int8 r = 0;
		unsigned __int8 g = 0;
		unsigned __int8 b = 0;
		unsigned __int8 a = 0;
	};

	struct CapturedImage
	{
		unsigned __int32 width = 0;
		unsigned __int32 height = 0;
		std::vector<PixelRgba> pixels;
	};

	struct TimingSummary
	{
		double callMinMs = 0.0;
		double callAvgMs = 0.0;
		double callMaxMs = 0.0;
		double frameAvgMs = 0.0;
	};

	struct ParityAssets
	{
		size_t quadImageId = 0;
		size_t redOpaqueId = 0;
		size_t blueOpaqueId = 0;
		size_t blueHalfAlphaId = 0;
	};

	class ScopeExit
	{
	public:
		explicit ScopeExit(std::function<void()> cleanup)
			: _mCleanup(std::move(cleanup))
		{
		}

		ScopeExit(const ScopeExit&) = delete;
		ScopeExit& operator=(const ScopeExit&) = delete;

		~ScopeExit()
		{
			if (_mCleanup)
			{
				_mCleanup();
			}
		}

	private:
		std::function<void()> _mCleanup;
	};

	void PumpWindowMessages()
	{
		MSG msg{};
		while (FALSE != PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
	}

	class TestD2DApp : public Windows::D2DApp
	{
	public:
		TestD2DApp(HINSTANCE hInstance, __int32 width = 256, __int32 height = 192)
			: Windows::D2DApp(hInstance)
		{
			mClientWidth = width;
			mClientHeight = height;
		}

		LRESULT msgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam) override
		{
			switch (mMessage)
			{
			case WM_ERASEBKGND:
				return 1;
			case WM_PAINT:
			{
				PAINTSTRUCT ps{};
				BeginPaint(hwnd, &ps);
				EndPaint(hwnd, &ps);
				return 0;
			}
			default:
				break;
			}
			return Windows::D2DApp::msgProc(hwnd, mMessage, wParam, lParam);
		}

		bool setWindowClientSize(unsigned __int32 width, unsigned __int32 height)
		{
			if (nullptr == mhMainWnd || !IsWindow(mhMainWnd))
			{
				return false;
			}
			if (0 == width || 0 == height)
			{
				return false;
			}

			mClientWidth = static_cast<__int32>(width);
			mClientHeight = static_cast<__int32>(height);

			RECT rect{ 0, 0, static_cast<LONG>(width), static_cast<LONG>(height) };
			const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(mhMainWnd, GWL_STYLE));
			const DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(mhMainWnd, GWL_EXSTYLE));
			if (FALSE == AdjustWindowRectEx(&rect, style, FALSE, exStyle))
			{
				return false;
			}

			if (FALSE == SetWindowPos(
				mhMainWnd,
				HWND_TOPMOST,
				100,
				100,
				static_cast<__int32>(rect.right - rect.left),
				static_cast<__int32>(rect.bottom - rect.top),
				SWP_SHOWWINDOW))
			{
				return false;
			}

			PumpWindowMessages();
			onResize();
			PumpWindowMessages();

			RECT actual{};
			if (FALSE == GetClientRect(mhMainWnd, &actual))
			{
				return false;
			}

			const unsigned __int32 actualW = static_cast<unsigned __int32>((std::max)(0L, actual.right - actual.left));
			const unsigned __int32 actualH = static_cast<unsigned __int32>((std::max)(0L, actual.bottom - actual.top));
			return actualW == width && actualH == height;
		}

	protected:
		void draw(const Framework::Timer&) override
		{
		}
	};

	class TestD3D12App : public Windows::D3D12App
	{
	public:
		TestD3D12App(HINSTANCE hInstance, __int32 width = 256, __int32 height = 192)
			: Windows::D3D12App(hInstance)
		{
			mClientWidth = width;
			mClientHeight = height;
		}

		void triggerResize(__int32 _W, __int32 _H, WPARAM sizeType = SIZE_RESTORED)
		{
			const LPARAM lParam = MAKELPARAM(static_cast<WORD>(_W), static_cast<WORD>(_H));
			SendMessageW(getMainWnd(), WM_SIZE, sizeType, lParam);
		}

	protected:
		void draw(const Framework::Timer&) override
		{
		}
	};

	std::string WideToUtf8(const std::wstring& _WS)
	{
		if (_WS.empty())
		{
			return {};
		}

		const __int32 requiredBytes = static_cast<__int32>(WideCharToMultiByte(
			CP_UTF8, 0, _WS.data(), static_cast<__int32>(_WS.size()), nullptr, 0, nullptr, nullptr));
		if (0 >= requiredBytes)
		{
			return {};
		}

		std::string result(static_cast<size_t>(requiredBytes), '\0');
		WideCharToMultiByte(
			CP_UTF8, 0, _WS.data(), static_cast<__int32>(_WS.size()), result.data(), requiredBytes, nullptr, nullptr);
		return result;
	}

	std::string FormatPixel(const PixelRgba& _PX)
	{
		std::ostringstream oss;
		oss << "("
			<< static_cast<__int32>(_PX.r) << ","
			<< static_cast<__int32>(_PX.g) << ","
			<< static_cast<__int32>(_PX.b) << ","
			<< static_cast<__int32>(_PX.a)
			<< ")";
		return oss.str();
	}

	std::string FormatPixelMismatch(
		const char* label,
		unsigned __int32 x,
		unsigned __int32 y,
		const PixelRgba& expected,
		const PixelRgba& pxD2D,
		const PixelRgba& pxD3D12)
	{
		std::ostringstream oss;
		oss << label
			<< " at (" << x << "," << y << ")"
			<< " expected=" << FormatPixel(expected)
			<< " d2d=" << FormatPixel(pxD2D)
			<< " d3d12=" << FormatPixel(pxD3D12);
		return oss.str();
	}

	std::string FormatMs(double _MS)
	{
		std::ostringstream oss;
		oss << std::fixed << std::setprecision(3) << _MS;
		return oss.str();
	}

	PixelRgba ReadPixel(const CapturedImage& _IMG, unsigned __int32 _X, unsigned __int32 _Y)
	{
		if (_X >= _IMG.width || _Y >= _IMG.height)
		{
			throw std::out_of_range("ReadPixel coordinates out of bounds");
		}
		return _IMG.pixels[static_cast<size_t>(_Y) * static_cast<size_t>(_IMG.width) + static_cast<size_t>(_X)];
	}

	__int32 MaxRgbDiff(const PixelRgba& _A, const PixelRgba& _B)
	{
		const __int32 dr = std::abs(static_cast<__int32>(_A.r) - static_cast<__int32>(_B.r));
		const __int32 dg = std::abs(static_cast<__int32>(_A.g) - static_cast<__int32>(_B.g));
		const __int32 db = std::abs(static_cast<__int32>(_A.b) - static_cast<__int32>(_B.b));
		return (std::max)(dr, (std::max)(dg, db));
	}

	bool RgbNear(const PixelRgba& _A, const PixelRgba& _B, __int32 _TOL)
	{
		return MaxRgbDiff(_A, _B) <= _TOL;
	}

	bool RgbaNear(const PixelRgba& _A, const PixelRgba& _B, __int32 _TOL)
	{
		return MaxRgbDiff(_A, _B) <= _TOL
			&& std::abs(static_cast<__int32>(_A.a) - static_cast<__int32>(_B.a)) <= _TOL;
	}

	size_t CountNonBlackRgbPixels(const CapturedImage& _IMG)
	{
		size_t count = 0;
		for (const PixelRgba& _PX : _IMG.pixels)
		{
			if (0 != _PX.r || 0 != _PX.g || 0 != _PX.b)
			{
				++count;
			}
		}
		return count;
	}

	bool IsImageAllBlackRgb(const CapturedImage& _IMG)
	{
		return 0 == CountNonBlackRgbPixels(_IMG);
	}

	bool ConvertReadback(const Rendering::ReadbackImage& _SRC, CapturedImage& outImage)
	{
		const size_t pixelCount = static_cast<size_t>(_SRC.width) * static_cast<size_t>(_SRC.height);
		if (0 == pixelCount || pixelCount * 4u != _SRC.rgbaPixels.size())
		{
			return false;
		}

		outImage.width = _SRC.width;
		outImage.height = _SRC.height;
		outImage.pixels.resize(pixelCount);
		for (size_t idx = 0; idx < pixelCount; ++idx)
		{
			const size_t offset = idx * 4u;
			outImage.pixels[idx] = PixelRgba{
				_SRC.rgbaPixels[offset + 0],
				_SRC.rgbaPixels[offset + 1],
				_SRC.rgbaPixels[offset + 2],
				_SRC.rgbaPixels[offset + 3]
			};
		}
		return true;
	}

	struct CaptureAttemptDiag
	{
		bool apiOk = false;
		bool boundsValid = true;
		DWORD lastError = 0;
		size_t nonBlackPixels = 0;
	};

	bool ReadBitmapToCapturedImage(
		HDC refDc,
		HBITMAP bitmap,
		unsigned __int32 width,
		unsigned __int32 height,
		CapturedImage& outImage)
	{
		BITMAPINFO bmi{};
		bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmi.bmiHeader.biWidth = static_cast<LONG>(width);
		bmi.bmiHeader.biHeight = -static_cast<LONG>(height);
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		bmi.bmiHeader.biCompression = BI_RGB;

		const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
		std::vector<unsigned __int8> bgra(pixelCount * 4u, 0);
		const __int32 rows = static_cast<__int32>(
			GetDIBits(refDc, bitmap, 0, static_cast<UINT>(height), bgra.data(), &bmi, DIB_RGB_COLORS));
		if (static_cast<__int32>(height) != rows)
		{
			return false;
		}

		outImage.width = width;
		outImage.height = height;
		outImage.pixels.resize(pixelCount);
		for (size_t idx = 0; idx < pixelCount; ++idx)
		{
			const size_t offset = idx * 4u;
			outImage.pixels[idx] = PixelRgba{
				bgra[offset + 2],
				bgra[offset + 1],
				bgra[offset + 0],
				bgra[offset + 3]
			};
		}
		return true;
	}

	bool CapturePrintWindowClient(
		HWND hwnd,
		unsigned __int32 width,
		unsigned __int32 height,
		CapturedImage& outImage,
		CaptureAttemptDiag& outDiag)
	{
		outDiag = {};
		HDC windowDc = GetDC(hwnd);
		if (nullptr == windowDc)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit releaseWindowDc([hwnd, windowDc] () { ReleaseDC(hwnd, windowDc); });

		HDC memDc = CreateCompatibleDC(windowDc);
		if (nullptr == memDc)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit deleteMemDc([memDc] () { DeleteDC(memDc); });

		HBITMAP bitmap = CreateCompatibleBitmap(windowDc, static_cast<__int32>(width), static_cast<__int32>(height));
		if (nullptr == bitmap)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit deleteBitmap([bitmap] () { DeleteObject(bitmap); });

		HGDIOBJ prevObj = SelectObject(memDc, bitmap);
		if (nullptr == prevObj || HGDI_ERROR == prevObj)
		{
			outDiag.lastError = GetLastError();
			return false;
		}

		bool bitmapSelected = true;
		ScopeExit restoreObj([memDc, prevObj, &bitmapSelected] ()
		{
			if (bitmapSelected)
			{
				SelectObject(memDc, prevObj);
				bitmapSelected = false;
			}
		});

		SetLastError(0);
		const BOOL captureOk = PrintWindow(hwnd, memDc, kPwClientOnly | kPwRenderFullContent);
		outDiag.lastError = GetLastError();
		if (FALSE == captureOk)
		{
			return false;
		}

		GdiFlush();

		// Unselect bitmap before GetDIBits as required by Win32 GDI.
		SelectObject(memDc, prevObj);
		bitmapSelected = false;

		if (!ReadBitmapToCapturedImage(windowDc, bitmap, width, height, outImage))
		{
			outDiag.lastError = GetLastError();
			return false;
		}

		outDiag.apiOk = true;
		outDiag.nonBlackPixels = CountNonBlackRgbPixels(outImage);
		return 0 < outDiag.nonBlackPixels;
	}

	bool CapturePrintWindowFullCrop(
		HWND hwnd,
		const RECT& winRect,
		const POINT& clientOrigin,
		unsigned __int32 expectedW,
		unsigned __int32 expectedH,
		CapturedImage& outImage,
		CaptureAttemptDiag& outDiag)
	{
		outDiag = {};
		const LONG winW = winRect.right - winRect.left;
		const LONG winH = winRect.bottom - winRect.top;
		const LONG cropX = clientOrigin.x - winRect.left;
		const LONG cropY = clientOrigin.y - winRect.top;
		if (0 >= winW
			|| 0 >= winH
			|| 0 > cropX
			|| 0 > cropY
			|| cropX + static_cast<LONG>(expectedW) > winW
			|| cropY + static_cast<LONG>(expectedH) > winH)
		{
			outDiag.boundsValid = false;
			return false;
		}

		HDC windowDc = GetDC(hwnd);
		if (nullptr == windowDc)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit releaseWindowDc([hwnd, windowDc] () { ReleaseDC(hwnd, windowDc); });

		HDC fullMemDc = CreateCompatibleDC(windowDc);
		if (nullptr == fullMemDc)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit deleteFullMemDc([fullMemDc] () { DeleteDC(fullMemDc); });

		HBITMAP fullBitmap = CreateCompatibleBitmap(windowDc, static_cast<__int32>(winW), static_cast<__int32>(winH));
		if (nullptr == fullBitmap)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit deleteFullBitmap([fullBitmap] () { DeleteObject(fullBitmap); });

		HGDIOBJ prevObj = SelectObject(fullMemDc, fullBitmap);
		if (nullptr == prevObj || HGDI_ERROR == prevObj)
		{
			outDiag.lastError = GetLastError();
			return false;
		}

		bool bitmapSelected = true;
		ScopeExit restoreObj([fullMemDc, prevObj, &bitmapSelected] ()
		{
			if (bitmapSelected)
			{
				SelectObject(fullMemDc, prevObj);
				bitmapSelected = false;
			}
		});

		SetLastError(0);
		const BOOL captureOk = PrintWindow(hwnd, fullMemDc, kPwRenderFullContent);
		outDiag.lastError = GetLastError();
		if (FALSE == captureOk)
		{
			return false;
		}

		GdiFlush();

		// Unselect bitmap before GetDIBits as required by Win32 GDI.
		SelectObject(fullMemDc, prevObj);
		bitmapSelected = false;

		CapturedImage fullImage;
		if (!ReadBitmapToCapturedImage(
			windowDc,
			fullBitmap,
			static_cast<unsigned __int32>(winW),
			static_cast<unsigned __int32>(winH),
			fullImage))
		{
			outDiag.lastError = GetLastError();
			return false;
		}

		outDiag.apiOk = true;
		outImage.width = expectedW;
		outImage.height = expectedH;
		outImage.pixels.resize(static_cast<size_t>(expectedW) * static_cast<size_t>(expectedH));
		for (unsigned __int32 y = 0; y < expectedH; ++y)
		{
			for (unsigned __int32 x = 0; x < expectedW; ++x)
			{
				const size_t dstIdx = static_cast<size_t>(y) * static_cast<size_t>(expectedW) + static_cast<size_t>(x);
				const size_t srcIdx =
					static_cast<size_t>(static_cast<unsigned __int32>(cropY) + y) * static_cast<size_t>(fullImage.width)
					+ static_cast<size_t>(static_cast<unsigned __int32>(cropX) + x);
				outImage.pixels[dstIdx] = fullImage.pixels[srcIdx];
			}
		}

		outDiag.nonBlackPixels = CountNonBlackRgbPixels(outImage);
		return 0 < outDiag.nonBlackPixels;
	}

	bool CaptureDesktopBitBlt(
		HWND hwnd,
		const POINT& clientOrigin,
		__int32 screenW,
		__int32 screenH,
		unsigned __int32 expectedW,
		unsigned __int32 expectedH,
		CapturedImage& outImage,
		CaptureAttemptDiag& outDiag)
	{
		outDiag = {};
		if (0 > clientOrigin.x
			|| 0 > clientOrigin.y
			|| clientOrigin.x + static_cast<LONG>(expectedW) > static_cast<LONG>(screenW)
			|| clientOrigin.y + static_cast<LONG>(expectedH) > static_cast<LONG>(screenH))
		{
			outDiag.boundsValid = false;
			return false;
		}

		const POINT center{
			clientOrigin.x + static_cast<LONG>(expectedW / 2u),
			clientOrigin.y + static_cast<LONG>(expectedH / 2u)
		};
		const HWND hit = WindowFromPoint(center);
		const HWND root = (nullptr != hit) ? GetAncestor(hit, GA_ROOT) : nullptr;
		if (hit != hwnd && root != hwnd)
		{
			std::cout
				<< "[DIAG] DesktopBitBlt occluded:"
				<< " hit=0x" << std::hex << reinterpret_cast<std::uintptr_t>(hit)
				<< " root=0x" << reinterpret_cast<std::uintptr_t>(root)
				<< " hwnd=0x" << reinterpret_cast<std::uintptr_t>(hwnd)
				<< std::dec << std::endl;
			return false;
		}

		HDC screenDc = GetDC(nullptr);
		if (nullptr == screenDc)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit releaseScreenDc([screenDc] () { ReleaseDC(nullptr, screenDc); });

		HDC memDc = CreateCompatibleDC(screenDc);
		if (nullptr == memDc)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit deleteMemDc([memDc] () { DeleteDC(memDc); });

		HBITMAP bitmap = CreateCompatibleBitmap(screenDc, static_cast<__int32>(expectedW), static_cast<__int32>(expectedH));
		if (nullptr == bitmap)
		{
			outDiag.lastError = GetLastError();
			return false;
		}
		ScopeExit deleteBitmap([bitmap] () { DeleteObject(bitmap); });

		HGDIOBJ prevObj = SelectObject(memDc, bitmap);
		if (nullptr == prevObj || HGDI_ERROR == prevObj)
		{
			outDiag.lastError = GetLastError();
			return false;
		}

		bool bitmapSelected = true;
		ScopeExit restoreObj([memDc, prevObj, &bitmapSelected] ()
		{
			if (bitmapSelected)
			{
				SelectObject(memDc, prevObj);
				bitmapSelected = false;
			}
		});

		SetLastError(0);
		const BOOL captureOk = BitBlt(
			memDc,
			0,
			0,
			static_cast<__int32>(expectedW),
			static_cast<__int32>(expectedH),
			screenDc,
			clientOrigin.x,
			clientOrigin.y,
			SRCCOPY);
		outDiag.lastError = GetLastError();
		if (FALSE == captureOk)
		{
			return false;
		}

		GdiFlush();

		// Unselect bitmap before GetDIBits as required by Win32 GDI.
		SelectObject(memDc, prevObj);
		bitmapSelected = false;

		if (!ReadBitmapToCapturedImage(screenDc, bitmap, expectedW, expectedH, outImage))
		{
			outDiag.lastError = GetLastError();
			return false;
		}

		outDiag.apiOk = true;
		outDiag.nonBlackPixels = CountNonBlackRgbPixels(outImage);
		return 0 < outDiag.nonBlackPixels;
	}

	void LogCaptureDiag(const char* pathName, const CaptureAttemptDiag& diag)
	{
		std::cout
			<< "[DIAG] D2D capture path=" << pathName
			<< " ok=" << (diag.apiOk ? "true" : "false")
			<< " boundsValid=" << (diag.boundsValid ? "true" : "false")
			<< " lastError=" << diag.lastError
			<< " nonBlackPixels=" << diag.nonBlackPixels
			<< std::endl;
	}

	bool CaptureWindowClient(
		HWND hwnd,
		unsigned __int32 expectedW,
		unsigned __int32 expectedH,
		CapturedImage& outImage)
	{
		if (nullptr == hwnd || !IsWindow(hwnd) || 0 == expectedW || 0 == expectedH)
		{
			std::cout << "[FAIL] CaptureWindowClient received invalid window or dimensions" << std::endl;
			return false;
		}

		RECT clientRect{};
		if (FALSE == GetClientRect(hwnd, &clientRect))
		{
			std::cout << "[FAIL] GetClientRect failed during D2D capture" << std::endl;
			return false;
		}

		const unsigned __int32 actualW = static_cast<unsigned __int32>((std::max)(0L, clientRect.right - clientRect.left));
		const unsigned __int32 actualH = static_cast<unsigned __int32>((std::max)(0L, clientRect.bottom - clientRect.top));
		if (expectedW != actualW || expectedH != actualH)
		{
			std::cout
				<< "[FAIL] D2D client area size mismatch: expected "
				<< expectedW << "x" << expectedH
				<< ", got " << actualW << "x" << actualH
				<< std::endl;
			return false;
		}

		RECT winRect{};
		const BOOL hasWinRect = GetWindowRect(hwnd, &winRect);
		POINT clientOrigin{ 0, 0 };
		const BOOL hasOrigin = ClientToScreen(hwnd, &clientOrigin);
		const __int32 screenW = static_cast<__int32>(GetSystemMetrics(SM_CXSCREEN));
		const __int32 screenH = static_cast<__int32>(GetSystemMetrics(SM_CYSCREEN));

		CapturedImage candidate;
		CaptureAttemptDiag diagClient;
		CaptureAttemptDiag diagFullCrop;
		CaptureAttemptDiag diagDesktop;
		const char* method = nullptr;

		if (CapturePrintWindowClient(hwnd, expectedW, expectedH, candidate, diagClient)
			&& !IsImageAllBlackRgb(candidate))
		{
			method = "PrintWindowClient";
		}
		else if (FALSE != hasWinRect
			&& FALSE != hasOrigin
			&& CapturePrintWindowFullCrop(hwnd, winRect, clientOrigin, expectedW, expectedH, candidate, diagFullCrop)
			&& !IsImageAllBlackRgb(candidate))
		{
			method = "PrintWindowFullCrop";
		}
		else if (FALSE != hasOrigin
			&& CaptureDesktopBitBlt(hwnd, clientOrigin, screenW, screenH, expectedW, expectedH, candidate, diagDesktop)
			&& !IsImageAllBlackRgb(candidate))
		{
			method = "DesktopBitBlt";
		}
		else
		{
			std::cout
				<< "[DIAG] D2D capture geometry"
				<< " winRect=(" << winRect.left << "," << winRect.top << "," << winRect.right << "," << winRect.bottom << ")"
				<< " hasWinRect=" << (FALSE != hasWinRect ? "true" : "false")
				<< " clientOrigin=(" << clientOrigin.x << "," << clientOrigin.y << ")"
				<< " hasOrigin=" << (FALSE != hasOrigin ? "true" : "false")
				<< " screen=" << screenW << "x" << screenH
				<< std::endl;
			LogCaptureDiag("PrintWindowClient", diagClient);
			LogCaptureDiag("PrintWindowFullCrop", diagFullCrop);
			LogCaptureDiag("DesktopBitBlt", diagDesktop);
			std::cout << "[FAIL] D2D client capture failed or produced a blank black frame" << std::endl;
			return false;
		}

		outImage = std::move(candidate);
		std::cout
			<< "PARITY_D2D_CAPTURE method=" << method
			<< " width=" << outImage.width
			<< " height=" << outImage.height
			<< std::endl;
		return true;
	}

	PixelRgba ExpectedQuadPixel(unsigned __int32 _DX, unsigned __int32 _DY)
	{
		const unsigned __int32 tx = _DX % 8u;
		const unsigned __int32 ty = _DY % 8u;
		if (4u > tx && 4u > ty)
		{
			return PixelRgba{ 255, 0, 0, 255 };
		}
		if (4u <= tx && 4u > ty)
		{
			return PixelRgba{ 0, 255, 0, 255 };
		}
		if (4u > tx && 4u <= ty)
		{
			return PixelRgba{ 0, 0, 255, 255 };
		}
		return PixelRgba{ 255, 255, 0, 255 };
	}

	void PopulateSolidImage(
		Resource::Image& image,
		__int32 width,
		__int32 height,
		unsigned __int8 r,
		unsigned __int8 g,
		unsigned __int8 b,
		unsigned __int8 a)
	{
		Resource::ImageInfo info;
		info.setSize(POINT{ width, height });
		info.setColorDepth(32);
		info.setBitCnt(4);
		info.setRGBA(true);

		const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
		std::vector<Resource::RGBAInfo> pixels;
		pixels.reserve(pixelCount);
		for (size_t idx = 0; idx < pixelCount; ++idx)
		{
			pixels.emplace_back(r, g, b, a);
		}
		image.setImage(&info, std::move(pixels));
		image.setLoadState(true);
	}

	bool CreateParityAssets(ParityAssets& outAssets)
	{
		outAssets.quadImageId = Resource::ImageManager::alloc();
		outAssets.redOpaqueId = Resource::ImageManager::alloc();
		outAssets.blueOpaqueId = Resource::ImageManager::alloc();
		outAssets.blueHalfAlphaId = Resource::ImageManager::alloc();

		__PARITY_CHECK(outAssets.quadImageId != outAssets.redOpaqueId, "quadImageId and redOpaqueId must be distinct");
		__PARITY_CHECK(outAssets.quadImageId != outAssets.blueOpaqueId, "quadImageId and blueOpaqueId must be distinct");
		__PARITY_CHECK(outAssets.quadImageId != outAssets.blueHalfAlphaId, "quadImageId and blueHalfAlphaId must be distinct");
		__PARITY_CHECK(outAssets.redOpaqueId != outAssets.blueOpaqueId, "redOpaqueId and blueOpaqueId must be distinct");
		__PARITY_CHECK(outAssets.redOpaqueId != outAssets.blueHalfAlphaId, "redOpaqueId and blueHalfAlphaId must be distinct");
		__PARITY_CHECK(outAssets.blueOpaqueId != outAssets.blueHalfAlphaId, "blueOpaqueId and blueHalfAlphaId must be distinct");

		Framework::ObserverPtr<Resource::Image> quadImg = Resource::ImageManager::get(outAssets.quadImageId);
		Resource::ImageInfo quadInfo;
		quadInfo.setSize(POINT{ 8, 8 });
		quadInfo.setColorDepth(32);
		quadInfo.setBitCnt(4);
		quadInfo.setRGBA(true);
		std::vector<Resource::RGBAInfo> quadPixels;
		quadPixels.reserve(64);
		for (unsigned __int32 y = 0; y < 8u; ++y)
		{
			for (unsigned __int32 x = 0; x < 8u; ++x)
			{
				const PixelRgba px = ExpectedQuadPixel(x, y);
				quadPixels.emplace_back(px.r, px.g, px.b, px.a);
			}
		}
		quadImg->setImage(&quadInfo, std::move(quadPixels));
		quadImg->setLoadState(true);

		PopulateSolidImage(*Resource::ImageManager::get(outAssets.redOpaqueId), 24, 24, 255, 0, 0, 255);
		PopulateSolidImage(*Resource::ImageManager::get(outAssets.blueOpaqueId), 24, 24, 0, 0, 255, 255);
		PopulateSolidImage(*Resource::ImageManager::get(outAssets.blueHalfAlphaId), 24, 24, 0, 0, 255, 128);
		return true;
	}

	void SubmitScalingAndDrawOrder(Rendering::IRenderingContext& ctx, const ParityAssets& assets)
	{
		Framework::ObserverPtr<Resource::Image> quadImg = Resource::ImageManager::get(assets.quadImageId);
		Framework::ObserverPtr<Resource::Image> redImg = Resource::ImageManager::get(assets.redOpaqueId);
		Framework::ObserverPtr<Resource::Image> blueImg = Resource::ImageManager::get(assets.blueOpaqueId);

		// Scaling: Fixed (8x8), Repeat (3x2 tiles = 24x16), Stretch (64x64).
		ctx.submit(Rendering::RenderCommand2D{ quadImg, RECT{ 12, 12, 20, 20 }, Rendering::ScaleMode::Fixed });
		ctx.submit(Rendering::RenderCommand2D{ quadImg, RECT{ 40, 12, 64, 28 }, Rendering::ScaleMode::Repeat });
		ctx.submit(Rendering::RenderCommand2D{ quadImg, RECT{ 88, 12, 152, 76 }, Rendering::ScaleMode::Stretch });

		// Draw order: opaque Red followed by overlapping opaque Blue.
		ctx.submit(Rendering::RenderCommand2D{ redImg, RECT{ 16, 88, 40, 112 }, Rendering::ScaleMode::Fixed });
		ctx.submit(Rendering::RenderCommand2D{ blueImg, RECT{ 28, 96, 52, 120 }, Rendering::ScaleMode::Fixed });
	}

	void SubmitMainParityScene(Rendering::IRenderingContext& ctx, const ParityAssets& assets)
	{
		SubmitScalingAndDrawOrder(ctx, assets);

		// Intentional alpha fix: opaque Red followed by overlapping semi-transparent Blue (alpha=128).
		Framework::ObserverPtr<Resource::Image> redImg = Resource::ImageManager::get(assets.redOpaqueId);
		Framework::ObserverPtr<Resource::Image> blueHalfImg = Resource::ImageManager::get(assets.blueHalfAlphaId);
		ctx.submit(Rendering::RenderCommand2D{ redImg, RECT{ 80, 88, 104, 112 }, Rendering::ScaleMode::Fixed });
		ctx.submit(Rendering::RenderCommand2D{ blueHalfImg, RECT{ 92, 96, 116, 120 }, Rendering::ScaleMode::Fixed });
	}

	void SubmitDebugTextScene(Rendering::IRenderingContext& ctx)
	{
		ctx.drawDebugText(12, 140, L"PARITY OK");
	}

	bool RunTimingFrames(
		const char* backendName,
		Rendering::IRenderingContext& ctx,
		const ParityAssets& assets,
		TimingSummary& outSummary)
	{
		Framework::ObserverPtr<Resource::Image> quadImg = Resource::ImageManager::get(assets.quadImageId);

		double callMinMs = (std::numeric_limits<double>::max)();
		double callMaxMs = 0.0;
		double callSumMs = 0.0;
		double frameSumMs = 0.0;

		Rendering::FrameTimingRecord prevRec{};
		for (__int32 frame = 0; frame < kTimingFrameCount; ++frame)
		{
			ctx.beginFrame();
			ctx.submit(Rendering::RenderCommand2D{ quadImg, RECT{ 12, 12, 20, 20 }, Rendering::ScaleMode::Fixed });
			ctx.present();
			ctx.endFrame();

			const Rendering::FrameTimingRecord rec = ctx.lastFrameTiming();
			__PARITY_CHECK(Rendering::FramePresentStatus::Succeeded == rec.status, std::string(backendName) + " timing frame failed");
			__PARITY_CHECK(0 == rec.errorCode, std::string(backendName) + " timing frame errorCode must be 0");
			__PARITY_CHECK(
				rec.frameStartTime <= rec.presentCallStartTime,
				std::string(backendName) + " frameStartTime must be <= presentCallStartTime");
			__PARITY_CHECK(
				rec.presentCallStartTime <= rec.presentCallEndTime,
				std::string(backendName) + " presentCallStartTime must be <= presentCallEndTime");
			if (0 < frame)
			{
				__PARITY_CHECK(prevRec.frameIndex < rec.frameIndex, std::string(backendName) + " frameIndex must strictly increase");
				__PARITY_CHECK(
					prevRec.presentCallEndTime <= rec.frameStartTime,
					std::string(backendName) + " previous presentCallEndTime must be <= next frameStartTime");
			}

			const double callMs = std::chrono::duration_cast<Framework::Milliseconds>(
				rec.presentCallEndTime - rec.presentCallStartTime).count();
			const double frameMs = std::chrono::duration_cast<Framework::Milliseconds>(
				rec.presentCallEndTime - rec.frameStartTime).count();

			callMinMs = (std::min)(callMinMs, callMs);
			callMaxMs = (std::max)(callMaxMs, callMs);
			callSumMs += callMs;
			frameSumMs += frameMs;
			prevRec = rec;
		}

		outSummary.callMinMs = callMinMs;
		outSummary.callMaxMs = callMaxMs;
		outSummary.callAvgMs = callSumMs / static_cast<double>(kTimingFrameCount);
		outSummary.frameAvgMs = frameSumMs / static_cast<double>(kTimingFrameCount);
		return true;
	}

	template <typename SubmitFn>
	bool PresentAndCaptureD3D12(
		TestD3D12App& app,
		unsigned __int32 expectedW,
		unsigned __int32 expectedH,
		SubmitFn&& submitFn,
		CapturedImage& outImage)
	{
		app.requestNextFrameReadback();
		app.beginFrame();
		submitFn(app);
		app.present();
		app.endFrame();

		const Rendering::FrameTimingRecord rec = app.lastFrameTiming();
		__PARITY_CHECK(Rendering::FramePresentStatus::Succeeded == rec.status, "D3D12 present failed during parity capture");
		__PARITY_CHECK(0 == rec.errorCode, "D3D12 present errorCode must be 0");

		Rendering::ReadbackImage readback;
		__PARITY_CHECK(true == app.takeLastReadback(readback), "D3D12 takeLastReadback() returned false");
		__PARITY_CHECK(expectedW == readback.width && expectedH == readback.height, "D3D12 readback dimensions mismatch");
		__PARITY_CHECK(true == ConvertReadback(readback, outImage), "Failed to convert D3D12 readback buffer");
		__PARITY_CHECK(false == IsImageAllBlackRgb(outImage), "D3D12 captured frame must not be blank black");
		return true;
	}

	template <typename SubmitFn>
	bool PresentAndCaptureD2D(
		TestD2DApp& app,
		unsigned __int32 expectedW,
		unsigned __int32 expectedH,
		SubmitFn&& submitFn,
		CapturedImage& outImage)
	{
		const HWND hwnd = app.getMainWnd();
		__PARITY_CHECK(nullptr != hwnd && IsWindow(hwnd), "D2D window handle must be valid");

		ShowWindow(hwnd, SW_SHOW);
		UpdateWindow(hwnd);
		PumpWindowMessages();
		(void)ValidateRect(hwnd, nullptr);

		for (__int32 pass = 0; pass < 2; ++pass)
		{
			app.beginFrame();
			submitFn(app);
			app.present();
			app.endFrame();

			const Rendering::FrameTimingRecord rec = app.lastFrameTiming();
			__PARITY_CHECK(Rendering::FramePresentStatus::Succeeded == rec.status, "D2D present failed during parity capture");
			__PARITY_CHECK(0 == rec.errorCode, "D2D present errorCode must be 0");
		}

		GdiFlush();
		(void)DwmFlush();
		Sleep(32);
		(void)DwmFlush();
		return CaptureWindowClient(hwnd, expectedW, expectedH, outImage);
	}

	bool CheckScalingParity(const CapturedImage& d2d, const CapturedImage& d3d12)
	{
		const PixelRgba black{ 0, 0, 0, 255 };
		__int32 maxFixedDiff = 0;
		for (unsigned __int32 dy = 0; dy < 8u; ++dy)
		{
			for (unsigned __int32 dx = 0; dx < 8u; ++dx)
			{
				const unsigned __int32 pxX = 12u + dx;
				const unsigned __int32 pxY = 12u + dy;
				const PixelRgba expected = ExpectedQuadPixel(dx, dy);
				const PixelRgba pxD2D = ReadPixel(d2d, pxX, pxY);
				const PixelRgba pxD3D12 = ReadPixel(d3d12, pxX, pxY);
				__PARITY_CHECK(
					true == RgbNear(expected, pxD2D, 2),
					FormatPixelMismatch("D2D Fixed pixel mismatch", pxX, pxY, expected, pxD2D, pxD3D12));
				__PARITY_CHECK(
					true == RgbNear(expected, pxD3D12, 2),
					FormatPixelMismatch("D3D12 Fixed pixel mismatch", pxX, pxY, expected, pxD2D, pxD3D12));
				const __int32 diff = MaxRgbDiff(pxD2D, pxD3D12);
				__PARITY_CHECK(
					2 >= diff,
					FormatPixelMismatch("Fixed scaling RGB diff exceeds 2", pxX, pxY, expected, pxD2D, pxD3D12));
				maxFixedDiff = (std::max)(maxFixedDiff, diff);
			}
		}

		__int32 maxRepeatDiff = 0;
		for (unsigned __int32 dy = 0; dy < 16u; ++dy)
		{
			for (unsigned __int32 dx = 0; dx < 24u; ++dx)
			{
				const unsigned __int32 pxX = 40u + dx;
				const unsigned __int32 pxY = 12u + dy;
				const PixelRgba expected = ExpectedQuadPixel(dx, dy);
				const PixelRgba pxD2D = ReadPixel(d2d, pxX, pxY);
				const PixelRgba pxD3D12 = ReadPixel(d3d12, pxX, pxY);
				__PARITY_CHECK(
					true == RgbNear(expected, pxD2D, 2),
					FormatPixelMismatch("D2D Repeat pixel mismatch", pxX, pxY, expected, pxD2D, pxD3D12));
				__PARITY_CHECK(
					true == RgbNear(expected, pxD3D12, 2),
					FormatPixelMismatch("D3D12 Repeat pixel mismatch", pxX, pxY, expected, pxD2D, pxD3D12));
				const __int32 diff = MaxRgbDiff(pxD2D, pxD3D12);
				__PARITY_CHECK(
					2 >= diff,
					FormatPixelMismatch("Repeat scaling RGB diff exceeds 2", pxX, pxY, expected, pxD2D, pxD3D12));
				maxRepeatDiff = (std::max)(maxRepeatDiff, diff);
			}
		}

		const unsigned __int32 borderPoints[4][2] = { { 39u, 12u }, { 64u, 12u }, { 40u, 11u }, { 40u, 28u } };
		for (size_t idx = 0; idx < 4; ++idx)
		{
			const unsigned __int32 bx = borderPoints[idx][0];
			const unsigned __int32 by = borderPoints[idx][1];
			const PixelRgba pxD2D = ReadPixel(d2d, bx, by);
			const PixelRgba pxD3D12 = ReadPixel(d3d12, bx, by);
			__PARITY_CHECK(
				true == RgbNear(black, pxD2D, 2),
				FormatPixelMismatch("D2D Repeat outside border must remain black", bx, by, black, pxD2D, pxD3D12));
			__PARITY_CHECK(
				true == RgbNear(black, pxD3D12, 2),
				FormatPixelMismatch("D3D12 Repeat outside border must remain black", bx, by, black, pxD2D, pxD3D12));
		}

		struct StretchSample
		{
			unsigned __int32 x;
			unsigned __int32 y;
			PixelRgba expected;
		};
		const StretchSample stretchSamples[8] = {
			{ 104u, 28u, PixelRgba{ 255,   0,   0, 255 } },
			{ 136u, 28u, PixelRgba{   0, 255,   0, 255 } },
			{ 104u, 60u, PixelRgba{   0,   0, 255, 255 } },
			{ 136u, 60u, PixelRgba{ 255, 255,   0, 255 } },
			{  92u, 16u, PixelRgba{ 255,   0,   0, 255 } },
			{ 147u, 16u, PixelRgba{   0, 255,   0, 255 } },
			{  92u, 71u, PixelRgba{   0,   0, 255, 255 } },
			{ 147u, 71u, PixelRgba{ 255, 255,   0, 255 } }
		};

		__int32 maxStretchCornerDiff = 0;
		for (size_t idx = 0; idx < 8; ++idx)
		{
			const unsigned __int32 sx = stretchSamples[idx].x;
			const unsigned __int32 sy = stretchSamples[idx].y;
			const PixelRgba expected = stretchSamples[idx].expected;
			const PixelRgba pxD2D = ReadPixel(d2d, sx, sy);
			const PixelRgba pxD3D12 = ReadPixel(d3d12, sx, sy);
			__PARITY_CHECK(
				true == RgbNear(expected, pxD2D, 16),
				FormatPixelMismatch("D2D Stretch quadrant sample mismatch", sx, sy, expected, pxD2D, pxD3D12));
			__PARITY_CHECK(
				true == RgbNear(expected, pxD3D12, 16),
				FormatPixelMismatch("D3D12 Stretch quadrant sample mismatch", sx, sy, expected, pxD2D, pxD3D12));
			const __int32 diff = MaxRgbDiff(pxD2D, pxD3D12);
			__PARITY_CHECK(
				16 >= diff,
				FormatPixelMismatch("Stretch quadrant RGB diff exceeds 16", sx, sy, expected, pxD2D, pxD3D12));
			maxStretchCornerDiff = (std::max)(maxStretchCornerDiff, diff);
		}

		std::cout
			<< "PARITY_SCALING status=PASS"
			<< " max_fixed_diff=" << maxFixedDiff
			<< " max_repeat_diff=" << maxRepeatDiff
			<< " max_stretch_corner_diff=" << maxStretchCornerDiff
			<< std::endl;
		return true;
	}

	bool CheckDrawOrderParity(const CapturedImage& d2d, const CapturedImage& d3d12)
	{
		const PixelRgba red{ 255, 0, 0, 255 };
		const PixelRgba blue{ 0, 0, 255, 255 };

		const PixelRgba redD2D = ReadPixel(d2d, 20u, 92u);
		const PixelRgba redD3D12 = ReadPixel(d3d12, 20u, 92u);
		const PixelRgba overlapD2D = ReadPixel(d2d, 32u, 100u);
		const PixelRgba overlapD3D12 = ReadPixel(d3d12, 32u, 100u);
		const PixelRgba overhangD2D = ReadPixel(d2d, 46u, 114u);
		const PixelRgba overhangD3D12 = ReadPixel(d3d12, 46u, 114u);

		__PARITY_CHECK(
			true == RgbNear(red, redD2D, 2),
			FormatPixelMismatch("D2D un-overlapped draw-order pixel must be Red", 20u, 92u, red, redD2D, redD3D12));
		__PARITY_CHECK(
			true == RgbNear(red, redD3D12, 2),
			FormatPixelMismatch("D3D12 un-overlapped draw-order pixel must be Red", 20u, 92u, red, redD2D, redD3D12));
		__PARITY_CHECK(
			true == RgbNear(blue, overlapD2D, 2),
			FormatPixelMismatch("D2D overlapped draw-order pixel must be Blue", 32u, 100u, blue, overlapD2D, overlapD3D12));
		__PARITY_CHECK(
			true == RgbNear(blue, overlapD3D12, 2),
			FormatPixelMismatch("D3D12 overlapped draw-order pixel must be Blue", 32u, 100u, blue, overlapD2D, overlapD3D12));
		__PARITY_CHECK(
			true == RgbNear(blue, overhangD2D, 2),
			FormatPixelMismatch("D2D overhang draw-order pixel must be Blue", 46u, 114u, blue, overhangD2D, overhangD3D12));
		__PARITY_CHECK(
			true == RgbNear(blue, overhangD3D12, 2),
			FormatPixelMismatch("D3D12 overhang draw-order pixel must be Blue", 46u, 114u, blue, overhangD2D, overhangD3D12));

		std::cout
			<< "PARITY_DRAW_ORDER status=PASS"
			<< " red_d2d=" << FormatPixel(redD2D)
			<< " red_d3d12=" << FormatPixel(redD3D12)
			<< " overlap_d2d=" << FormatPixel(overlapD2D)
			<< " overlap_d3d12=" << FormatPixel(overlapD3D12)
			<< " overhang_d2d=" << FormatPixel(overhangD2D)
			<< " overhang_d3d12=" << FormatPixel(overhangD3D12)
			<< std::endl;
		return true;
	}

	bool CheckAlphaIntentionalFix(const CapturedImage& d2d, const CapturedImage& d3d12)
	{
		const PixelRgba red{ 255, 0, 0, 255 };
		const PixelRgba opaqueBlue{ 0, 0, 255, 255 };
		const PixelRgba expectedBlend{ 127, 0, 128, 255 };
		const PixelRgba expectedBlueOverBlack{ 0, 0, 128, 255 };

		const PixelRgba redD2D = ReadPixel(d2d, 84u, 92u);
		const PixelRgba redD3D12 = ReadPixel(d3d12, 84u, 92u);
		const PixelRgba overlapD2D = ReadPixel(d2d, 96u, 100u);
		const PixelRgba overlapD3D12 = ReadPixel(d3d12, 96u, 100u);
		const PixelRgba blackD2D = ReadPixel(d2d, 110u, 114u);
		const PixelRgba blackD3D12 = ReadPixel(d3d12, 110u, 114u);

		__PARITY_CHECK(
			true == RgbNear(red, redD2D, 2),
			FormatPixelMismatch("D2D un-overlapped alpha-scene pixel must be Red", 84u, 92u, red, redD2D, redD3D12));
		__PARITY_CHECK(
			true == RgbNear(red, redD3D12, 2),
			FormatPixelMismatch("D3D12 un-overlapped alpha-scene pixel must be Red", 84u, 92u, red, redD2D, redD3D12));

		// D2DApp creates bitmaps with D2D1_ALPHA_MODE_IGNORE so alpha=128 renders as opaque Blue.
		__PARITY_CHECK(
			5 >= overlapD2D.r && 5 >= overlapD2D.g && 250 <= overlapD2D.b,
			FormatPixelMismatch("D2D alpha overlap must reflect D2D1_ALPHA_MODE_IGNORE", 96u, 100u, opaqueBlue, overlapD2D, overlapD3D12));
		__PARITY_CHECK(
			5 >= blackD2D.r && 5 >= blackD2D.g && 250 <= blackD2D.b,
			FormatPixelMismatch("D2D alpha-over-black must reflect D2D1_ALPHA_MODE_IGNORE", 110u, 114u, opaqueBlue, blackD2D, blackD3D12));

		// D3D12 implements straight-alpha blending.
		__PARITY_CHECK(
			true == RgbaNear(expectedBlend, overlapD3D12, 3),
			FormatPixelMismatch("D3D12 alpha overlap mismatch", 96u, 100u, expectedBlend, overlapD2D, overlapD3D12));
		__PARITY_CHECK(
			true == RgbaNear(expectedBlueOverBlack, blackD3D12, 3),
			FormatPixelMismatch("D3D12 alpha-over-black mismatch", 110u, 114u, expectedBlueOverBlack, blackD2D, blackD3D12));

		std::cout
			<< "PARITY_ALPHA_INTENTIONAL_FIX"
			<< " overlap_d2d=" << FormatPixel(overlapD2D)
			<< " overlap_d3d12=" << FormatPixel(overlapD3D12)
			<< " black_d2d=" << FormatPixel(blackD2D)
			<< " black_d3d12=" << FormatPixel(blackD3D12)
			<< " note=\"D2D uses D2D1_ALPHA_MODE_IGNORE; D3D12 implements straight-alpha blending\""
			<< " status=PASS"
			<< std::endl;
		return true;
	}

	bool CheckDebugTextParity(const CapturedImage& d2d, const CapturedImage& d3d12)
	{
		unsigned __int32 d2dBright = 0;
		unsigned __int32 d3d12Bright = 0;
		for (unsigned __int32 y = 136u; y <= 172u; ++y)
		{
			for (unsigned __int32 x = 12u; x <= 200u; ++x)
			{
				const PixelRgba pxD2D = ReadPixel(d2d, x, y);
				if (160 < pxD2D.r && 160 < pxD2D.g && 160 < pxD2D.b)
				{
					++d2dBright;
				}
				const PixelRgba pxD3D12 = ReadPixel(d3d12, x, y);
				if (160 < pxD3D12.r && 160 < pxD3D12.g && 160 < pxD3D12.b)
				{
					++d3d12Bright;
				}
			}
		}

		__PARITY_CHECK(
			0 < d2dBright,
			"D2D debug text band [12..200, 136..172] brightPixels=" + std::to_string(d2dBright)
				+ " d3d12BrightPixels=" + std::to_string(d3d12Bright));
		__PARITY_CHECK(
			0 < d3d12Bright,
			"D3D12 debug text band [12..200, 136..172] brightPixels=" + std::to_string(d3d12Bright)
				+ " d2dBrightPixels=" + std::to_string(d2dBright));

		const PixelRgba black{ 0, 0, 0, 255 };
		for (unsigned __int32 y = 174u; y <= 186u; ++y)
		{
			for (unsigned __int32 x = 12u; x <= 60u; ++x)
			{
				const PixelRgba pxD2D = ReadPixel(d2d, x, y);
				const PixelRgba pxD3D12 = ReadPixel(d3d12, x, y);
				__PARITY_CHECK(
					16 > pxD2D.r && 16 > pxD2D.g && 16 > pxD2D.b,
					FormatPixelMismatch("D2D debug text control region must remain dark", x, y, black, pxD2D, pxD3D12));
				__PARITY_CHECK(
					16 > pxD3D12.r && 16 > pxD3D12.g && 16 > pxD3D12.b,
					FormatPixelMismatch("D3D12 debug text control region must remain dark", x, y, black, pxD2D, pxD3D12));
			}
		}

		std::cout
			<< "PARITY_DEBUG_TEXT"
			<< " d2d_bright_pixels=" << d2dBright
			<< " d3d12_bright_pixels=" << d3d12Bright
			<< " status=PASS"
			<< std::endl;
		return true;
	}

	bool CheckResizeRecoveryParity(
		const CapturedImage& d2dResized,
		const CapturedImage& d3d12Resized,
		const std::string& debugErrorsText)
	{
		__PARITY_CHECK(
			kResizeWidth == d2dResized.width && kResizeHeight == d2dResized.height,
			"D2D resized capture dimensions must be 320x224");
		__PARITY_CHECK(
			kResizeWidth == d3d12Resized.width && kResizeHeight == d3d12Resized.height,
			"D3D12 resized capture dimensions must be 320x224");

		const unsigned __int32 fixedPoints[4][2] = { { 13u, 13u }, { 18u, 13u }, { 13u, 18u }, { 18u, 18u } };
		for (size_t idx = 0; idx < 4; ++idx)
		{
			const unsigned __int32 x = fixedPoints[idx][0];
			const unsigned __int32 y = fixedPoints[idx][1];
			const PixelRgba expected = ExpectedQuadPixel(x - 12u, y - 12u);
			const PixelRgba pxD2D = ReadPixel(d2dResized, x, y);
			const PixelRgba pxD3D12 = ReadPixel(d3d12Resized, x, y);
			__PARITY_CHECK(
				true == RgbNear(expected, pxD2D, 2),
				FormatPixelMismatch("D2D resized Fixed quadrant pixel mismatch", x, y, expected, pxD2D, pxD3D12));
			__PARITY_CHECK(
				true == RgbNear(expected, pxD3D12, 2),
				FormatPixelMismatch("D3D12 resized Fixed quadrant pixel mismatch", x, y, expected, pxD2D, pxD3D12));
			__PARITY_CHECK(
				2 >= MaxRgbDiff(pxD2D, pxD3D12),
				FormatPixelMismatch("Resized Fixed quadrant RGB diff exceeds 2", x, y, expected, pxD2D, pxD3D12));
		}

		const PixelRgba red{ 255, 0, 0, 255 };
		const PixelRgba blue{ 0, 0, 255, 255 };
		const PixelRgba black{ 0, 0, 0, 255 };

		const PixelRgba redD2D = ReadPixel(d2dResized, 20u, 92u);
		const PixelRgba redD3D12 = ReadPixel(d3d12Resized, 20u, 92u);
		const PixelRgba overlapD2D = ReadPixel(d2dResized, 32u, 100u);
		const PixelRgba overlapD3D12 = ReadPixel(d3d12Resized, 32u, 100u);
		const PixelRgba overhangD2D = ReadPixel(d2dResized, 46u, 114u);
		const PixelRgba overhangD3D12 = ReadPixel(d3d12Resized, 46u, 114u);
		const PixelRgba expandedD2D = ReadPixel(d2dResized, 300u, 200u);
		const PixelRgba expandedD3D12 = ReadPixel(d3d12Resized, 300u, 200u);

		__PARITY_CHECK(
			true == RgbNear(red, redD2D, 2),
			FormatPixelMismatch("D2D resized draw-order Red pixel mismatch", 20u, 92u, red, redD2D, redD3D12));
		__PARITY_CHECK(
			true == RgbNear(red, redD3D12, 2),
			FormatPixelMismatch("D3D12 resized draw-order Red pixel mismatch", 20u, 92u, red, redD2D, redD3D12));
		__PARITY_CHECK(
			true == RgbNear(blue, overlapD2D, 2),
			FormatPixelMismatch("D2D resized draw-order overlap Blue pixel mismatch", 32u, 100u, blue, overlapD2D, overlapD3D12));
		__PARITY_CHECK(
			true == RgbNear(blue, overlapD3D12, 2),
			FormatPixelMismatch("D3D12 resized draw-order overlap Blue pixel mismatch", 32u, 100u, blue, overlapD2D, overlapD3D12));
		__PARITY_CHECK(
			true == RgbNear(blue, overhangD2D, 2),
			FormatPixelMismatch("D2D resized draw-order overhang Blue pixel mismatch", 46u, 114u, blue, overhangD2D, overhangD3D12));
		__PARITY_CHECK(
			true == RgbNear(blue, overhangD3D12, 2),
			FormatPixelMismatch("D3D12 resized draw-order overhang Blue pixel mismatch", 46u, 114u, blue, overhangD2D, overhangD3D12));
		__PARITY_CHECK(
			true == RgbNear(black, expandedD2D, 2),
			FormatPixelMismatch("D2D expanded area must remain black", 300u, 200u, black, expandedD2D, expandedD3D12));
		__PARITY_CHECK(
			true == RgbNear(black, expandedD3D12, 2),
			FormatPixelMismatch("D3D12 expanded area must remain black", 300u, 200u, black, expandedD2D, expandedD3D12));

		std::cout
			<< "PARITY_RESIZE_RECOVERY size=" << kResizeWidth << "x" << kResizeHeight
			<< " d3d12_debug_errors=" << debugErrorsText
			<< " status=PASS"
			<< std::endl;
		return true;
	}

	void PrintTimingSummary(const char* backendName, const TimingSummary& summary)
	{
		std::cout
			<< "PARITY_TIMING backend=" << backendName
			<< " frames=" << kTimingFrameCount
			<< " call_min_ms=" << FormatMs(summary.callMinMs)
			<< " call_avg_ms=" << FormatMs(summary.callAvgMs)
			<< " call_max_ms=" << FormatMs(summary.callMaxMs)
			<< " frame_avg_ms=" << FormatMs(summary.frameAvgMs)
			<< " status=PASS"
			<< std::endl;
	}
} // namespace

int main()
{
	try
	{
		Resource::ImageManager::initialize();
		ScopeExit imageManagerCleanup([] ()
		{
			Resource::ImageManager::clear();
			Resource::ImageManager::finalize();
		});

		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		ParityAssets assets;
		if (!CreateParityAssets(assets))
		{
			return 1;
		}

		CapturedImage d3d12Main;
		CapturedImage d3d12Text;
		CapturedImage d3d12Resized;
		TimingSummary d3d12Timing;
		std::string d3d12DebugErrorsText = "NA";

		// Scope 1: D3D12 singleton lifetime — verify hardware adapter first and fail fast on WARP/software.
		{
			TestD3D12App d3d12App(hInstance, static_cast<__int32>(kBaseWidth), static_cast<__int32>(kBaseHeight));
			d3d12App.initialize();
			ScopeExit stopD3D12([&d3d12App] () { d3d12App.stopRendering(); });

			const Rendering::D3D12AdapterInfo& adapterInfo = d3d12App.adapterInfo();
			{
				std::ostringstream oss;
				oss << "PARITY_ADAPTER description=\"" << WideToUtf8(adapterInfo.description)
					<< "\" vendorId=0x" << std::hex << std::uppercase << adapterInfo.vendorId
					<< " deviceId=0x" << adapterInfo.deviceId
					<< std::dec
					<< " isHardware=" << (adapterInfo.isHardware ? "true" : "false");
				std::cout << oss.str() << std::endl;
			}
			if (!adapterInfo.isHardware)
			{
				std::cout << "[FAIL] Hardware D3D12 adapter required; software/WARP adapter rejected" << std::endl;
				return 1;
			}

			if (!PresentAndCaptureD3D12(
				d3d12App,
				kBaseWidth,
				kBaseHeight,
				[&assets] (Rendering::IRenderingContext& ctx) { SubmitMainParityScene(ctx, assets); },
				d3d12Main))
			{
				return 1;
			}

			if (!PresentAndCaptureD3D12(
				d3d12App,
				kBaseWidth,
				kBaseHeight,
				[] (Rendering::IRenderingContext& ctx) { SubmitDebugTextScene(ctx); },
				d3d12Text))
			{
				return 1;
			}

			d3d12App.triggerResize(static_cast<__int32>(kResizeWidth), static_cast<__int32>(kResizeHeight), SIZE_RESTORED);
			if (!PresentAndCaptureD3D12(
				d3d12App,
				kResizeWidth,
				kResizeHeight,
				[&assets] (Rendering::IRenderingContext& ctx) { SubmitScalingAndDrawOrder(ctx, assets); },
				d3d12Resized))
			{
				return 1;
			}

#ifdef _DEBUG
			if (!d3d12App.hasInfoQueue())
			{
				std::cout << "[FAIL] D3D12 debug info queue must be present in Debug builds" << std::endl;
				return 1;
			}
			const std::optional<unsigned __int64> resizeErrors = d3d12App.debugLayerErrorCount();
			if (!resizeErrors.has_value() || 0 != *resizeErrors)
			{
				std::cout << "[FAIL] D3D12 debug layer reported errors after resize/recovery" << std::endl;
				return 1;
			}
			d3d12DebugErrorsText = std::to_string(*resizeErrors);
#endif

			d3d12App.triggerResize(static_cast<__int32>(kBaseWidth), static_cast<__int32>(kBaseHeight), SIZE_RESTORED);
			if (!RunTimingFrames("D3D12", d3d12App, assets, d3d12Timing))
			{
				return 1;
			}

#ifdef _DEBUG
			const std::optional<unsigned __int64> finalErrors = d3d12App.debugLayerErrorCount();
			if (!finalErrors.has_value() || 0 != *finalErrors)
			{
				std::cout << "[FAIL] D3D12 debug layer reported errors after timing run" << std::endl;
				return 1;
			}
#endif
		}

		CapturedImage d2dMain;
		CapturedImage d2dText;
		CapturedImage d2dResized;
		TimingSummary d2dTiming;

		// Scope 2: D2D singleton lifetime — completely separate from D3D12App via App::mApp.
		{
			TestD2DApp d2dApp(hInstance, static_cast<__int32>(kBaseWidth), static_cast<__int32>(kBaseHeight));
			d2dApp.initialize();
			ScopeExit stopD2D([&d2dApp] () { d2dApp.stopRendering(); });

			if (!d2dApp.setWindowClientSize(kBaseWidth, kBaseHeight))
			{
				std::cout << "[FAIL] Failed to set initial D2D client area size to 256x192" << std::endl;
				return 1;
			}

			if (!PresentAndCaptureD2D(
				d2dApp,
				kBaseWidth,
				kBaseHeight,
				[&assets] (Rendering::IRenderingContext& ctx) { SubmitMainParityScene(ctx, assets); },
				d2dMain))
			{
				return 1;
			}

			if (!PresentAndCaptureD2D(
				d2dApp,
				kBaseWidth,
				kBaseHeight,
				[] (Rendering::IRenderingContext& ctx) { SubmitDebugTextScene(ctx); },
				d2dText))
			{
				return 1;
			}

			if (!d2dApp.setWindowClientSize(kResizeWidth, kResizeHeight))
			{
				std::cout << "[FAIL] Failed to resize D2D client area to 320x224" << std::endl;
				return 1;
			}

			if (!PresentAndCaptureD2D(
				d2dApp,
				kResizeWidth,
				kResizeHeight,
				[&assets] (Rendering::IRenderingContext& ctx) { SubmitScalingAndDrawOrder(ctx, assets); },
				d2dResized))
			{
				return 1;
			}

			if (!d2dApp.setWindowClientSize(kBaseWidth, kBaseHeight))
			{
				std::cout << "[FAIL] Failed to restore D2D client area size to 256x192" << std::endl;
				return 1;
			}

			if (!RunTimingFrames("D2D", d2dApp, assets, d2dTiming))
			{
				return 1;
			}
		}

		// Compare all 6 AC-06 parity items.
		if (!CheckScalingParity(d2dMain, d3d12Main))
		{
			return 1;
		}
		if (!CheckDrawOrderParity(d2dMain, d3d12Main))
		{
			return 1;
		}
		if (!CheckAlphaIntentionalFix(d2dMain, d3d12Main))
		{
			return 1;
		}
		if (!CheckDebugTextParity(d2dText, d3d12Text))
		{
			return 1;
		}
		if (!CheckResizeRecoveryParity(d2dResized, d3d12Resized, d3d12DebugErrorsText))
		{
			return 1;
		}

		PrintTimingSummary("D2D", d2dTiming);
		PrintTimingSummary("D3D12", d3d12Timing);
		std::cout << "All D2D vs D3D12 hardware parity checks passed." << std::endl;
		return 0;
	}
	catch (const std::exception& ex)
	{
		std::cout << "[FAIL] FATAL: " << ex.what() << std::endl;
		return 2;
	}
	catch (...)
	{
		std::cout << "[FAIL] FATAL: unknown exception" << std::endl;
		return 2;
	}
}
