//--------------------------------------------------------------------------------------
// File: BackendTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Deterministic test suite for backend selection, capability declarations, and the
// Direct3D 12 rendering backend lifecycle, readback, blending, cache invalidation,
// command lifetime safety, debug text rendering, and readback thread safety.
//--------------------------------------------------------------------------------------
#include <Windows.h>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "../IsatroniaFrame/Isatronia/Platform/D2DApp.h"
#include "../IsatroniaFrame/Isatronia/Platform/D3D12App.h"
#include "../IsatroniaFrame/Isatronia/Platform/DDApp.h"
#include "../IsatroniaFrame/Isatronia/Platform/RenderingBackend.h"
#include "../IsatroniaFrame/Isatronia/Rendering/D3D12Renderer.h"
#include "../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h"
#include "../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h"
#include "../IsatroniaFrame/Isatronia/Resource/Image.h"
#include "../IsatroniaFrame/Isatronia/Resource/ImageInfo.h"

#define __BACKEND_CHECK(condition, message) \
	do \
	{ \
		if (!(condition)) \
		{ \
			std::cout << "[FAIL] " << testName << ": " << (message) << " (line " << __LINE__ << ")" << std::endl; \
			return false; \
		} \
	} while (false)

namespace
{
	namespace Framework = Isatronia::Framework;
	namespace Rendering = Isatronia::Rendering;
	namespace RenderingBackend = Isatronia::Windows::RenderingBackend;
	namespace Resource = Isatronia::Resource;
	namespace Windows = Isatronia::Windows;

	struct PixelRgba
	{
		unsigned __int8 r = 0;
		unsigned __int8 g = 0;
		unsigned __int8 b = 0;
		unsigned __int8 a = 0;
	};

	class CScopeExit
	{
	public:
		explicit CScopeExit(std::function<void()> cleanup)
			: _mCleanup(std::move(cleanup))
		{
		}

		CScopeExit(const CScopeExit&) = delete;
		CScopeExit& operator=(const CScopeExit&) = delete;

		~CScopeExit()
		{
			if (_mCleanup)
			{
				_mCleanup();
			}
		}

	private:
		std::function<void()> _mCleanup;
	};

	class CTestD3D12App : public Windows::D3D12App
	{
	public:
		CTestD3D12App(HINSTANCE hInstance, __int32 width = 160, __int32 height = 120)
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

		void triggerMove(__int32 _X, __int32 _Y)
		{
			const LPARAM lParam = MAKELPARAM(static_cast<WORD>(_X), static_cast<WORD>(_Y));
			SendMessageW(getMainWnd(), WM_MOVE, 0, lParam);
		}

		void destroyWindowForTest()
		{
			if (nullptr != mhMainWnd && IsWindow(mhMainWnd))
			{
				mDestroying = true;
				DestroyWindow(mhMainWnd);
				mhMainWnd = nullptr;
				mDestroying = false;
			}
		}

	protected:
		void draw(const Framework::Timer&) override
		{
		}
	};

	class CTestD2DApp : public Windows::D2DApp
	{
	public:
		explicit CTestD2DApp(HINSTANCE hInstance)
			: Windows::D2DApp(hInstance)
		{
		}

	protected:
		void draw(const Framework::Timer&) override
		{
		}
	};

	class CTestDDApp : public Windows::DDApp
	{
	public:
		explicit CTestDDApp(HINSTANCE hInstance)
			: Windows::DDApp(hInstance)
		{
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

	PixelRgba ReadPixel(const Rendering::ReadbackImage& _IMG, unsigned __int32 _X, unsigned __int32 _Y)
	{
		const size_t offset = (static_cast<size_t>(_Y) * static_cast<size_t>(_IMG.width) + static_cast<size_t>(_X)) * 4u;
		return PixelRgba{
			_IMG.rgbaPixels[offset + 0],
			_IMG.rgbaPixels[offset + 1],
			_IMG.rgbaPixels[offset + 2],
			_IMG.rgbaPixels[offset + 3]
		};
	}

	bool PixelsEqual(const PixelRgba& _A, const PixelRgba& _B)
	{
		return _A.r == _B.r && _A.g == _B.g && _A.b == _B.b && _A.a == _B.a;
	}

	bool PixelsNear(const PixelRgba& _A, const PixelRgba& _B, __int32 _TOL)
	{
		return std::abs(static_cast<__int32>(_A.r) - static_cast<__int32>(_B.r)) <= _TOL
			&& std::abs(static_cast<__int32>(_A.g) - static_cast<__int32>(_B.g)) <= _TOL
			&& std::abs(static_cast<__int32>(_A.b) - static_cast<__int32>(_B.b)) <= _TOL
			&& std::abs(static_cast<__int32>(_A.a) - static_cast<__int32>(_B.a)) <= _TOL;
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

	size_t CreateManagedSolidImage(
		__int32 width,
		__int32 height,
		unsigned __int8 r,
		unsigned __int8 g,
		unsigned __int8 b,
		unsigned __int8 a)
	{
		const size_t imageId = Resource::ImageManager::alloc();
		Framework::ObserverPtr<Resource::Image> image = Resource::ImageManager::get(imageId);
		PopulateSolidImage(*image, width, height, r, g, b, a);
		return imageId;
	}

	bool CheckDebugLayerClean(const char* testName, const CTestD3D12App& app)
	{
#ifdef _DEBUG
		__BACKEND_CHECK(true == app.hasInfoQueue(), "D3D12 debug info queue must be present in Debug builds");
		const std::optional<unsigned __int64> errorCount = app.debugLayerErrorCount();
		__BACKEND_CHECK(true == errorCount.has_value(), "debugLayerErrorCount() must return a value");
		__BACKEND_CHECK(0 == *errorCount, "D3D12 debug layer reported errors or corruption");
#else
		(void)testName;
		(void)app;
#endif
		return true;
	}

	bool CheckTimingRecordSucceeded(
		const char* testName,
		const Rendering::FrameTimingRecord& record,
		const Framework::TimePoint* prevEndTime)
	{
		__BACKEND_CHECK(Rendering::FramePresentStatus::Succeeded == record.status, "frame status must be Succeeded");
		__BACKEND_CHECK(0 == record.errorCode, "frame errorCode must be 0");
		__BACKEND_CHECK(record.frameStartTime <= record.presentCallStartTime, "frameStartTime must be <= presentCallStartTime");
		__BACKEND_CHECK(record.presentCallStartTime <= record.presentCallEndTime, "presentCallStartTime must be <= presentCallEndTime");
		if (nullptr != prevEndTime)
		{
			__BACKEND_CHECK(*prevEndTime <= record.frameStartTime, "previous presentCallEndTime must be <= next frameStartTime");
		}
		return true;
	}

	bool CheckTimingRecordFailed(const char* testName, const Rendering::FrameTimingRecord& record)
	{
		__BACKEND_CHECK(Rendering::FramePresentStatus::Failed == record.status, "frame status must be Failed");
		__BACKEND_CHECK(0 != record.errorCode, "failed frame errorCode must be non-zero");
		__BACKEND_CHECK(record.frameStartTime <= record.presentCallStartTime, "failed frameStartTime must be <= presentCallStartTime");
		__BACKEND_CHECK(record.presentCallStartTime <= record.presentCallEndTime, "failed presentCallStartTime must be <= presentCallEndTime");
		return true;
	}

	bool HasWhitePixelInRect(
		const Rendering::ReadbackImage& img,
		unsigned __int32 left,
		unsigned __int32 top,
		unsigned __int32 right,
		unsigned __int32 bottom)
	{
		for (unsigned __int32 y = top; y <= bottom && y < img.height; ++y)
		{
			for (unsigned __int32 x = left; x <= right && x < img.width; ++x)
			{
				const PixelRgba px = ReadPixel(img, x, y);
				if (200 < px.r && 200 < px.g && 200 < px.b)
				{
					return true;
				}
			}
		}
		return false;
	}

	bool TestBackendSelectionAndFallbackChain()
	{
		const char* testName = "testBackendSelectionAndFallbackChain";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		const Rendering::BackendType unknownBackend = static_cast<Rendering::BackendType>(99);

		// ParseBackendType (case-insensitive).
		__BACKEND_CHECK(Rendering::BackendType::D3D12 == RenderingBackend::ParseBackendType(L"d3d12"), "ParseBackendType(d3d12)");
		__BACKEND_CHECK(Rendering::BackendType::D3D12 == RenderingBackend::ParseBackendType(L"D3D12"), "ParseBackendType(D3D12)");
		__BACKEND_CHECK(Rendering::BackendType::D2D == RenderingBackend::ParseBackendType(L"d2d"), "ParseBackendType(d2d)");
		__BACKEND_CHECK(Rendering::BackendType::D2D == RenderingBackend::ParseBackendType(L"D2D"), "ParseBackendType(D2D)");
		__BACKEND_CHECK(Rendering::BackendType::DDraw == RenderingBackend::ParseBackendType(L"ddraw"), "ParseBackendType(ddraw)");
		__BACKEND_CHECK(Rendering::BackendType::DDraw == RenderingBackend::ParseBackendType(L"DDraw"), "ParseBackendType(DDraw)");
		__BACKEND_CHECK(Rendering::BackendType::OpenGL == RenderingBackend::ParseBackendType(L"opengl"), "ParseBackendType(opengl)");
		__BACKEND_CHECK(Rendering::BackendType::OpenGL == RenderingBackend::ParseBackendType(L"gl"), "ParseBackendType(gl)");
		__BACKEND_CHECK(Rendering::BackendType::Auto == RenderingBackend::ParseBackendType(L"unknown"), "ParseBackendType(unknown)");
		__BACKEND_CHECK(Rendering::BackendType::Auto == RenderingBackend::ParseBackendType(L""), "ParseBackendType(empty)");

		// ParseCommandLine (--backend=, /backend=, nullptr).
		__BACKEND_CHECK(Rendering::BackendType::D3D12 == RenderingBackend::ParseCommandLine(L"--backend=d3d12"), "ParseCommandLine(--backend=d3d12)");
		__BACKEND_CHECK(Rendering::BackendType::D3D12 == RenderingBackend::ParseCommandLine(L"/backend=D3D12"), "ParseCommandLine(/backend=D3D12)");
		__BACKEND_CHECK(Rendering::BackendType::D2D == RenderingBackend::ParseCommandLine(L"app.exe --smoke-test --backend=d2d"), "ParseCommandLine(d2d)");
		__BACKEND_CHECK(Rendering::BackendType::DDraw == RenderingBackend::ParseCommandLine(L"app.exe /backend=ddraw --extra"), "ParseCommandLine(ddraw)");
		__BACKEND_CHECK(Rendering::BackendType::OpenGL == RenderingBackend::ParseCommandLine(L"--backend=opengl"), "ParseCommandLine(opengl)");
		__BACKEND_CHECK(Rendering::BackendType::OpenGL == RenderingBackend::ParseCommandLine(L"--backend=gl"), "ParseCommandLine(gl)");
		__BACKEND_CHECK(Rendering::BackendType::Auto == RenderingBackend::ParseCommandLine(L"--backend=unknown"), "ParseCommandLine(unknown)");
		__BACKEND_CHECK(Rendering::BackendType::Auto == RenderingBackend::ParseCommandLine(L""), "ParseCommandLine(empty)");
		__BACKEND_CHECK(Rendering::BackendType::Auto == RenderingBackend::ParseCommandLine(nullptr), "ParseCommandLine(nullptr)");

		// IsBackendSupported.
		__BACKEND_CHECK(true == RenderingBackend::IsBackendSupported(Rendering::BackendType::D3D12), "D3D12 must be supported");
		__BACKEND_CHECK(true == RenderingBackend::IsBackendSupported(Rendering::BackendType::D2D), "D2D must be supported");
		__BACKEND_CHECK(true == RenderingBackend::IsBackendSupported(Rendering::BackendType::DDraw), "DDraw must be supported");
		__BACKEND_CHECK(false == RenderingBackend::IsBackendSupported(Rendering::BackendType::OpenGL), "OpenGL must be unsupported");
		__BACKEND_CHECK(false == RenderingBackend::IsBackendSupported(Rendering::BackendType::Auto), "Auto must be unsupported");
		__BACKEND_CHECK(false == RenderingBackend::IsBackendSupported(unknownBackend), "unknown backend must be unsupported");

		// BuildFallbackChain and ResolveBackend.
		struct ChainCase
		{
			Rendering::BackendType requested;
			Rendering::BackendType expected;
		};
		const ChainCase cases[6] = {
			{ Rendering::BackendType::D3D12, Rendering::BackendType::D3D12 },
			{ Rendering::BackendType::D2D, Rendering::BackendType::D2D },
			{ Rendering::BackendType::DDraw, Rendering::BackendType::DDraw },
			{ Rendering::BackendType::Auto, Rendering::BackendType::DDraw },
			{ Rendering::BackendType::OpenGL, Rendering::BackendType::DDraw },
			{ unknownBackend, Rendering::BackendType::DDraw }
		};
		for (size_t idx = 0; idx < 6; ++idx)
		{
			const std::vector<Rendering::BackendType> chain = RenderingBackend::BuildFallbackChain(cases[idx].requested);
			__BACKEND_CHECK(1 == chain.size(), "fallback chain must have exactly 1 entry");
			__BACKEND_CHECK(cases[idx].expected == chain.front(), "fallback chain front mismatch");
			__BACKEND_CHECK(chain.front() == RenderingBackend::ResolveBackend(cases[idx].requested), "ResolveBackend must match BuildFallbackChain().front()");
		}

		// Live backendType(), supports(), and adapter description for D3D12App.
		{
			CTestD3D12App d3d12App(hInstance, 160, 120);
			__BACKEND_CHECK(Rendering::BackendType::D3D12 == d3d12App.backendType(), "D3D12App backendType mismatch");
			__BACKEND_CHECK(true == d3d12App.supports(Rendering::BackendCapability::HardwareAcceleration), "D3D12 HardwareAcceleration");
			__BACKEND_CHECK(true == d3d12App.supports(Rendering::BackendCapability::AlphaBlending), "D3D12 AlphaBlending");
			__BACKEND_CHECK(true == d3d12App.supports(Rendering::BackendCapability::ShaderSupport), "D3D12 ShaderSupport");
			__BACKEND_CHECK(true == d3d12App.supports(Rendering::BackendCapability::D3D12Support), "D3D12 D3D12Support");
			__BACKEND_CHECK(false == d3d12App.supports(Rendering::BackendCapability::MSAA), "D3D12 MSAA must be false");
			__BACKEND_CHECK(false == d3d12App.supports(Rendering::BackendCapability::FrameBufferFetch), "D3D12 FrameBufferFetch must be false");

			d3d12App.initialize();
			const Rendering::D3D12AdapterInfo& info = d3d12App.adapterInfo();
			__BACKEND_CHECK(false == info.description.empty(), "D3D12 adapter description must not be empty");
			std::cout
				<< "D3D12_ADAPTER description=\"" << WideToUtf8(info.description)
				<< "\" isHardware=" << (info.isHardware ? "true" : "false")
				<< std::endl;
			if (!CheckDebugLayerClean(testName, d3d12App))
			{
				return false;
			}
			d3d12App.stopRendering();
		}

		// Live backendType() and supports() for D2DApp.
		{
			CTestD2DApp d2dApp(hInstance);
			__BACKEND_CHECK(Rendering::BackendType::D2D == d2dApp.backendType(), "D2DApp backendType mismatch");
			__BACKEND_CHECK(true == d2dApp.supports(Rendering::BackendCapability::HardwareAcceleration), "D2D HardwareAcceleration");
			__BACKEND_CHECK(true == d2dApp.supports(Rendering::BackendCapability::AlphaBlending), "D2D AlphaBlending");
			__BACKEND_CHECK(false == d2dApp.supports(Rendering::BackendCapability::ShaderSupport), "D2D ShaderSupport must be false");
			__BACKEND_CHECK(false == d2dApp.supports(Rendering::BackendCapability::D3D12Support), "D2D D3D12Support must be false");
			__BACKEND_CHECK(false == d2dApp.supports(Rendering::BackendCapability::MSAA), "D2D MSAA must be false");
			__BACKEND_CHECK(false == d2dApp.supports(Rendering::BackendCapability::FrameBufferFetch), "D2D FrameBufferFetch must be false");
		}

		// Live backendType() and supports() for DDApp.
		{
			CTestDDApp ddApp(hInstance);
			__BACKEND_CHECK(Rendering::BackendType::DDraw == ddApp.backendType(), "DDApp backendType mismatch");
			__BACKEND_CHECK(false == ddApp.supports(Rendering::BackendCapability::HardwareAcceleration), "DDraw HardwareAcceleration must be false");
			__BACKEND_CHECK(false == ddApp.supports(Rendering::BackendCapability::AlphaBlending), "DDraw AlphaBlending must be false");
			__BACKEND_CHECK(false == ddApp.supports(Rendering::BackendCapability::ShaderSupport), "DDraw ShaderSupport must be false");
			__BACKEND_CHECK(false == ddApp.supports(Rendering::BackendCapability::D3D12Support), "DDraw D3D12Support must be false");
			__BACKEND_CHECK(false == ddApp.supports(Rendering::BackendCapability::MSAA), "DDraw MSAA must be false");
			__BACKEND_CHECK(false == ddApp.supports(Rendering::BackendCapability::FrameBufferFetch), "DDraw FrameBufferFetch must be false");
		}

		return true;
	}

	bool TestInitFailureCleanupAndPreInitPresent()
	{
		const char* testName = "testInitFailureCleanupAndPreInitPresent";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		CScopeExit clearImages([] () { Resource::ImageManager::clear(); });

		// 0x0 client dimensions: initialize() must throw std::runtime_error without modal dialog.
		{
			CTestD3D12App app(hInstance, 0, 0);
			bool threw = false;
			try
			{
				app.initialize();
			}
			catch (const std::runtime_error&)
			{
				threw = true;
			}
			__BACKEND_CHECK(true == threw, "initialize() with 0x0 client size must throw std::runtime_error");
			__BACKEND_CHECK(false == app.isInitialized(), "isInitialized() must be false after 0x0 init failure");

			app.beginFrame();
			app.present();
			app.endFrame();
			const Rendering::FrameTimingRecord rec = app.lastFrameTiming();
			if (!CheckTimingRecordFailed(testName, rec))
			{
				return false;
			}
			__BACKEND_CHECK(1 == rec.frameIndex, "post-init-failure present must increment frameIndex to 1");
		}

		// Negative client dimensions: initialize() must throw std::runtime_error.
		{
			CTestD3D12App app(hInstance, -64, 120);
			bool threw = false;
			try
			{
				app.initialize();
			}
			catch (const std::runtime_error&)
			{
				threw = true;
			}
			__BACKEND_CHECK(true == threw, "initialize() with negative client size must throw std::runtime_error");
			__BACKEND_CHECK(false == app.isInitialized(), "isInitialized() must be false after negative init failure");

			app.beginFrame();
			app.present();
			app.endFrame();
			if (!CheckTimingRecordFailed(testName, app.lastFrameTiming()))
			{
				return false;
			}
		}

		// Pre-init submit/present discards command A and never leaks into a future initialized frame.
		{
			CTestD3D12App app(hInstance, 160, 120);
			__BACKEND_CHECK(false == app.isInitialized(), "new D3D12App must start uninitialized");

			const size_t idA = CreateManagedSolidImage(16, 16, 0, 255, 0, 255);
			Framework::ObserverPtr<Resource::Image> imgA = Resource::ImageManager::get(idA);

			app.beginFrame();
			app.submit(Rendering::RenderCommand2D{ imgA, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
			app.drawDebugText(0, 0, L"stale");
			app.present();
			app.endFrame();
			const Rendering::FrameTimingRecord preInitRec = app.lastFrameTiming();
			if (!CheckTimingRecordFailed(testName, preInitRec))
			{
				return false;
			}
			__BACKEND_CHECK(1 == preInitRec.frameIndex, "pre-init present must record frameIndex 1");

			Resource::ImageManager::release(idA);

			app.initialize();
			__BACKEND_CHECK(true == app.isInitialized(), "app must report initialized after initialize()");

			app.requestNextFrameReadback();
			app.beginFrame();
			app.present();
			app.endFrame();
			const Rendering::FrameTimingRecord postInitRec = app.lastFrameTiming();
			if (!CheckTimingRecordSucceeded(testName, postInitRec, &preInitRec.presentCallEndTime))
			{
				return false;
			}

			Rendering::ReadbackImage readback;
			__BACKEND_CHECK(true == app.takeLastReadback(readback), "expected readback after initialized present");
			__BACKEND_CHECK(160 == readback.width && 120 == readback.height, "readback dimensions must match 160x120");
			const PixelRgba black{ 0, 0, 0, 255 };
			__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(readback, 12, 12)), "discarded command A must not leak into initialized frame");
			__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(readback, 80, 60)), "center pixel must be opaque black");
			__BACKEND_CHECK(false == HasWhitePixelInRect(readback, 0, 0, 64, 16), "discarded debug text must not leak into initialized frame");

			if (!CheckDebugLayerClean(testName, app))
			{
				return false;
			}
			app.stopRendering();
		}

		return true;
	}

	bool TestClearVSyncResizeAndExit()
	{
		const char* testName = "testClearVSyncResizeAndExit";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		const PixelRgba black{ 0, 0, 0, 255 };

		CTestD3D12App app(hInstance, 160, 120);
		app.initialize();
		__BACKEND_CHECK(true == app.isInitialized(), "app must be initialized");

		// Empty frame clear readback at 160x120.
		app.requestNextFrameReadback();
		app.beginFrame();
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord rec1 = app.lastFrameTiming();
		if (!CheckTimingRecordSucceeded(testName, rec1, nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rb1;
		__BACKEND_CHECK(true == app.takeLastReadback(rb1), "expected initial readback");
		__BACKEND_CHECK(160 == rb1.width && 120 == rb1.height, "initial readback must be 160x120");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb1, 0, 0)), "top-left must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb1, 159, 0)), "top-right must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb1, 0, 119)), "bottom-left must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb1, 159, 119)), "bottom-right must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb1, 80, 60)), "center must be black");

		// Resize to 240x160 via WM_SIZE.
		app.triggerResize(240, 160, SIZE_RESTORED);
		app.requestNextFrameReadback();
		app.beginFrame();
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord rec2 = app.lastFrameTiming();
		if (!CheckTimingRecordSucceeded(testName, rec2, &rec1.presentCallEndTime))
		{
			return false;
		}
		Rendering::ReadbackImage rb2;
		__BACKEND_CHECK(true == app.takeLastReadback(rb2), "expected resized readback");
		__BACKEND_CHECK(240 == rb2.width && 160 == rb2.height, "resized readback must be 240x160");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb2, 239, 159)), "resized corner must be black");

		// Minimized WM_SIZE (0x0): D3D12App::onResize() retains the prior non-zero device size,
		// so verify the app stays initialized without crashing or emitting debug-layer errors.
		app.triggerResize(0, 0, SIZE_MINIMIZED);
		__BACKEND_CHECK(true == app.isInitialized(), "app must stay initialized on minimized 0x0 WM_SIZE");
		app.beginFrame();
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord minRec = app.lastFrameTiming();
		__BACKEND_CHECK(rec2.frameIndex + 1 == minRec.frameIndex, "minimized present must advance frameIndex by 1");
		__BACKEND_CHECK(rec2.presentCallEndTime <= minRec.frameStartTime, "minimized present must remain monotonic");
		__BACKEND_CHECK(minRec.frameStartTime <= minRec.presentCallStartTime, "minimized frameStartTime must be <= presentCallStartTime");
		__BACKEND_CHECK(minRec.presentCallStartTime <= minRec.presentCallEndTime, "minimized presentCallStartTime must be <= presentCallEndTime");
		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}

		// Restore via WM_SIZE (192x128) and verify present succeeds with new readback dimensions.
		app.triggerResize(192, 128, SIZE_RESTORED);
		app.requestNextFrameReadback();
		app.beginFrame();
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord restoreRec = app.lastFrameTiming();
		if (!CheckTimingRecordSucceeded(testName, restoreRec, &minRec.presentCallEndTime))
		{
			return false;
		}
		Rendering::ReadbackImage rb3;
		__BACKEND_CHECK(true == app.takeLastReadback(rb3), "expected restored readback");
		__BACKEND_CHECK(192 == rb3.width && 128 == rb3.height, "restored readback must be 192x128");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb3, 191, 127)), "restored corner must be black");

		// WM_MOVE must not break subsequent frames or resize.
		app.triggerMove(32, 48);
		app.triggerResize(160, 120, SIZE_RESTORED);
		app.requestNextFrameReadback();
		app.beginFrame();
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord moveRec = app.lastFrameTiming();
		if (!CheckTimingRecordSucceeded(testName, moveRec, &restoreRec.presentCallEndTime))
		{
			return false;
		}
		Rendering::ReadbackImage rb4;
		__BACKEND_CHECK(true == app.takeLastReadback(rb4), "expected post-move readback");
		__BACKEND_CHECK(160 == rb4.width && 120 == rb4.height, "post-move readback must be 160x120");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}

		// stopRendering() leaves uninitialized state and subsequent present() fails cleanly.
		app.stopRendering();
		__BACKEND_CHECK(false == app.isInitialized(), "isInitialized() must be false after stopRendering()");
		app.beginFrame();
		app.present();
		app.endFrame();
		if (!CheckTimingRecordFailed(testName, app.lastFrameTiming()))
		{
			return false;
		}
		return true;
	}

	bool TestFenceStressAndDebugLayer()
	{
		const char* testName = "testFenceStressAndDebugLayer";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		CScopeExit clearImages([] () { Resource::ImageManager::clear(); });

		CTestD3D12App app(hInstance, 160, 120);
		app.initialize();

		const size_t imgId = CreateManagedSolidImage(16, 16, 200, 100, 50, 255);
		Framework::ObserverPtr<Resource::Image> img = Resource::ImageManager::get(imgId);

		const __int32 sizes[4][2] = {
			{ 160, 120 },
			{ 200, 140 },
			{ 128, 96 },
			{ 180, 130 }
		};

		Rendering::FrameTimingRecord prevRec{};
		bool hasPrev = false;
		for (__int32 frame = 0; frame < 20; ++frame)
		{
			if (0 == (frame % 5))
			{
				const __int32 stage = frame / 5;
				app.triggerResize(sizes[stage][0], sizes[stage][1], SIZE_RESTORED);
			}
			if (19 == frame)
			{
				app.requestNextFrameReadback();
			}
			app.beginFrame();
			app.submit(Rendering::RenderCommand2D{ img, RECT{ 12, 12, 28, 28 }, Rendering::ScaleMode::Fixed });
			app.present();
			app.endFrame();

			const Rendering::FrameTimingRecord rec = app.lastFrameTiming();
			if (!CheckTimingRecordSucceeded(testName, rec, hasPrev ? &prevRec.presentCallEndTime : nullptr))
			{
				return false;
			}
			if (hasPrev)
			{
				__BACKEND_CHECK(prevRec.frameIndex < rec.frameIndex, "frameIndex must strictly increase");
			}
			prevRec = rec;
			hasPrev = true;
		}

		Rendering::ReadbackImage readback;
		__BACKEND_CHECK(true == app.takeLastReadback(readback), "expected readback on frame 20");
		__BACKEND_CHECK(180 == readback.width && 130 == readback.height, "frame 20 readback must be 180x130");
		const PixelRgba expected{ 200, 100, 50, 255 };
		__BACKEND_CHECK(true == PixelsEqual(expected, ReadPixel(readback, 20, 20)), "frame 20 sprite pixel mismatch");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}
		app.stopRendering();
		return true;
	}

	bool TestAsymmetricRgbaFixedRepeatStretch()
	{
		const char* testName = "testAsymmetricRgbaFixedRepeatStretch";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		CScopeExit clearImages([] () { Resource::ImageManager::clear(); });

		CTestD3D12App app(hInstance, 160, 120);
		app.initialize();

		// 4x4 image with distinct corner colors (R, G, B, Y) and distinct interior pixels.
		const PixelRgba pattern[16] = {
			{ 255,   0,   0, 255 }, { 220,  40,  10, 255 }, {  30, 210,  20, 255 }, {   0, 255,   0, 255 },
			{ 200,  10,  50, 255 }, { 180,  90,  30, 255 }, {  60, 170,  80, 255 }, {  15, 220,  60, 255 },
			{  40,  30, 210, 255 }, {  80,  60, 190, 255 }, { 190, 160,  40, 255 }, { 210, 200,  20, 255 },
			{   0,   0, 255, 255 }, {  20,  40, 230, 255 }, { 230, 210,  30, 255 }, { 255, 255,   0, 255 }
		};

		const size_t imgId = Resource::ImageManager::alloc();
		Framework::ObserverPtr<Resource::Image> img = Resource::ImageManager::get(imgId);
		Resource::ImageInfo info;
		info.setSize(POINT{ 4, 4 });
		info.setColorDepth(32);
		info.setBitCnt(4);
		info.setRGBA(true);
		std::vector<Resource::RGBAInfo> pixels;
		pixels.reserve(16);
		for (size_t idx = 0; idx < 16; ++idx)
		{
			pixels.emplace_back(pattern[idx].r, pattern[idx].g, pattern[idx].b, pattern[idx].a);
		}
		img->setImage(&info, std::move(pixels));
		img->setLoadState(true);

		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ img, RECT{ 16, 20, 20, 24 }, Rendering::ScaleMode::Fixed });
		app.submit(Rendering::RenderCommand2D{ img, RECT{ 32, 16, 44, 28 }, Rendering::ScaleMode::Repeat });
		app.submit(Rendering::RenderCommand2D{ img, RECT{ 80, 16, 112, 48 }, Rendering::ScaleMode::Stretch });
		app.present();
		app.endFrame();

		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rb;
		__BACKEND_CHECK(true == app.takeLastReadback(rb), "expected readback for Fixed/Repeat/Stretch");

		const PixelRgba black{ 0, 0, 0, 255 };

		// Fixed: exact 4x4 orientation and RGBA channel ordering.
		for (unsigned __int32 dy = 0; dy < 4; ++dy)
		{
			for (unsigned __int32 dx = 0; dx < 4; ++dx)
			{
				const PixelRgba actual = ReadPixel(rb, 16 + dx, 20 + dy);
				const PixelRgba expected = pattern[dy * 4 + dx];
				__BACKEND_CHECK(true == PixelsEqual(expected, actual), "Fixed mode pixel mismatch (orientation or channel swap)");
			}
		}
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, 15, 20)), "Fixed left outside must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, 20, 20)), "Fixed right outside must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, 16, 19)), "Fixed top outside must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, 16, 24)), "Fixed bottom outside must be black");

		// Repeat: 3x3 tiles across [32,44) x [16,28).
		for (unsigned __int32 dy = 0; dy < 12; ++dy)
		{
			for (unsigned __int32 dx = 0; dx < 12; ++dx)
			{
				const PixelRgba actual = ReadPixel(rb, 32 + dx, 16 + dy);
				const PixelRgba expected = pattern[(dy % 4) * 4 + (dx % 4)];
				__BACKEND_CHECK(true == PixelsEqual(expected, actual), "Repeat mode tile pixel mismatch");
			}
		}
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, 31, 16)), "Repeat left outside must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, 44, 16)), "Repeat right outside must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, 32, 15)), "Repeat top outside must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, 32, 28)), "Repeat bottom outside must be black");

		// Stretch: 8x scale across [80,112) x [16,48).
		const PixelRgba tl = ReadPixel(rb, 80, 16);
		const PixelRgba tr = ReadPixel(rb, 111, 16);
		const PixelRgba bl = ReadPixel(rb, 80, 47);
		const PixelRgba br = ReadPixel(rb, 111, 47);
		__BACKEND_CHECK(200 < tl.r && 50 > tl.g && 50 > tl.b, "Stretch top-left must be predominantly Red");
		__BACKEND_CHECK(50 > tr.r && 200 < tr.g && 50 > tr.b, "Stretch top-right must be predominantly Green");
		__BACKEND_CHECK(50 > bl.r && 50 > bl.g && 200 < bl.b, "Stretch bottom-left must be predominantly Blue");
		__BACKEND_CHECK(200 < br.r && 200 < br.g && 50 > br.b, "Stretch bottom-right must be predominantly Yellow");

		const PixelRgba mid = ReadPixel(rb, 95, 31);
		__BACKEND_CHECK(0 < mid.r && 0 < mid.g && 0 < mid.b, "Stretch interior must be non-black blended color");
		__BACKEND_CHECK(false == PixelsEqual(pattern[5], mid), "Stretch interior must be linearly filtered");
		__BACKEND_CHECK(false == PixelsEqual(pattern[6], mid), "Stretch interior must be linearly filtered");
		__BACKEND_CHECK(false == PixelsEqual(pattern[9], mid), "Stretch interior must be linearly filtered");
		__BACKEND_CHECK(false == PixelsEqual(pattern[10], mid), "Stretch interior must be linearly filtered");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}
		app.stopRendering();
		return true;
	}

	bool TestStraightAlphaBlending()
	{
		const char* testName = "testStraightAlphaBlending";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		CScopeExit clearImages([] () { Resource::ImageManager::clear(); });

		CTestD3D12App app(hInstance, 160, 120);
		app.initialize();

		const size_t redId = CreateManagedSolidImage(16, 16, 255, 0, 0, 255);
		const size_t blueHalfId = CreateManagedSolidImage(16, 16, 0, 0, 255, 128);
		const size_t greenZeroId = CreateManagedSolidImage(16, 16, 0, 255, 0, 0);

		Framework::ObserverPtr<Resource::Image> redImg = Resource::ImageManager::get(redId);
		Framework::ObserverPtr<Resource::Image> blueHalfImg = Resource::ImageManager::get(blueHalfId);
		Framework::ObserverPtr<Resource::Image> greenZeroImg = Resource::ImageManager::get(greenZeroId);

		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ redImg, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
		app.submit(Rendering::RenderCommand2D{ blueHalfImg, RECT{ 14, 14, 30, 30 }, Rendering::ScaleMode::Fixed });
		app.submit(Rendering::RenderCommand2D{ greenZeroImg, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
		app.submit(Rendering::RenderCommand2D{ greenZeroImg, RECT{ 40, 40, 56, 56 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();

		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rb;
		__BACKEND_CHECK(true == app.takeLastReadback(rb), "expected readback for alpha blending test");

		const PixelRgba redExpected{ 255, 0, 0, 255 };
		const PixelRgba blendExpected{ 127, 0, 128, 255 };
		const PixelRgba blueOverBlackExpected{ 0, 0, 128, 255 };
		const PixelRgba blackExpected{ 0, 0, 0, 255 };
		__BACKEND_CHECK(true == PixelsEqual(redExpected, ReadPixel(rb, 11, 11)), "un-overlapped red with alpha=0 green overlay must remain pure red");
		__BACKEND_CHECK(true == PixelsNear(blendExpected, ReadPixel(rb, 18, 18), 3), "straight-alpha overlap pixel must match ~(127, 0, 128, 255)");
		__BACKEND_CHECK(true == PixelsNear(blueOverBlackExpected, ReadPixel(rb, 28, 28), 3), "straight-alpha blue overhang over black must match ~(0, 0, 128, 255)");
		__BACKEND_CHECK(true == PixelsEqual(blackExpected, ReadPixel(rb, 48, 48)), "alpha=0 green overlay over black must remain opaque black");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}
		app.stopRendering();
		return true;
	}

	bool TestResourceIdReuseAndRevisionInvalidation()
	{
		const char* testName = "testResourceIdReuseAndRevisionInvalidation";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		CScopeExit clearImages([] () { Resource::ImageManager::clear(); });

		// Revision monotonicity and move preservation on standalone Image.
		{
			Resource::Image img;
			const unsigned __int64 rev0 = img.getRevision();
			__BACKEND_CHECK(1 <= rev0, "initial Image revision must be >= 1");

			img.initialize();
			const unsigned __int64 rev1 = img.getRevision();
			__BACKEND_CHECK(rev1 > rev0, "initialize() must increment revision");

			PopulateSolidImage(img, 4, 4, 10, 20, 30, 255);
			const unsigned __int64 rev2 = img.getRevision();
			__BACKEND_CHECK(rev2 > rev1, "setImage()/setLoadState() must increment revision");

			Resource::RGBAInfo green(0, 255, 0, 255);
			img.setPixel(1, 2, green);
			const unsigned __int64 rev3 = img.getRevision();
			__BACKEND_CHECK(rev3 > rev2, "in-bounds setPixel() must increment revision");

			Resource::RGBAInfo blue(0, 0, 255, 255);
			img.setPixel(4, 0, blue);
			__BACKEND_CHECK(rev3 == img.getRevision(), "out-of-bounds setPixel() must not increment revision");

			img.unloadImage();
			const unsigned __int64 rev4 = img.getRevision();
			__BACKEND_CHECK(rev4 > rev3, "unloadImage() must increment revision");

			img.finalize();
			const unsigned __int64 rev5 = img.getRevision();
			__BACKEND_CHECK(rev5 > rev4, "finalize() must increment revision");

			Resource::Image moved(std::move(img));
			__BACKEND_CHECK(rev5 == moved.getRevision(), "move constructor must preserve revision");
		}

		CTestD3D12App app(hInstance, 160, 120);
		app.initialize();
		Resource::ImageManager::clear();

		// 1. Solid Red 8x8.
		const size_t id = CreateManagedSolidImage(8, 8, 255, 0, 0, 255);
		Framework::ObserverPtr<Resource::Image> img = Resource::ImageManager::get(id);
		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ img, RECT{ 10, 10, 18, 18 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rb1;
		__BACKEND_CHECK(true == app.takeLastReadback(rb1), "expected red readback");
		const PixelRgba red{ 255, 0, 0, 255 };
		const PixelRgba green{ 0, 255, 0, 255 };
		const PixelRgba blue{ 0, 0, 255, 255 };
		const PixelRgba magenta{ 255, 0, 255, 255 };
		const PixelRgba cyan{ 0, 255, 255, 255 };
		const PixelRgba black{ 0, 0, 0, 255 };
		__BACKEND_CHECK(true == PixelsEqual(red, ReadPixel(rb1, 10, 10)), "initial (10,10) must be Red");
		__BACKEND_CHECK(true == PixelsEqual(red, ReadPixel(rb1, 12, 13)), "initial (12,13) must be Red");

		// 2. Single-pixel setPixel(2, 3, Green) + out-of-bounds setPixel(8, 0, Blue).
		const unsigned __int64 revRed = img->getRevision();
		Resource::RGBAInfo pxGreen(0, 255, 0, 255);
		img->setPixel(2, 3, pxGreen);
		const unsigned __int64 revGreen = img->getRevision();
		__BACKEND_CHECK(revGreen > revRed, "setPixel(2, 3) must increment revision");
		Resource::RGBAInfo pxBlue(0, 0, 255, 255);
		img->setPixel(8, 0, pxBlue);
		__BACKEND_CHECK(revGreen == img->getRevision(), "out-of-bounds setPixel(8, 0) must not increment revision");

		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ img, RECT{ 10, 10, 18, 18 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rb2;
		__BACKEND_CHECK(true == app.takeLastReadback(rb2), "expected green-mutated readback");
		__BACKEND_CHECK(true == PixelsEqual(green, ReadPixel(rb2, 12, 13)), "mutated pixel (2,3) at screen (12,13) must be Green");
		__BACKEND_CHECK(true == PixelsEqual(red, ReadPixel(rb2, 10, 10)), "unmodified pixel (0,0) at screen (10,10) must remain Red");

		// 3. Release id and reuse the same id with solid Blue 8x8.
		const unsigned __int64 revBeforeRelease = img->getRevision();
		Resource::ImageManager::release(id);
		const size_t reusedId = CreateManagedSolidImage(8, 8, 0, 0, 255, 255);
		__BACKEND_CHECK(id == reusedId, "expected ImageManager to reuse released id");
		Framework::ObserverPtr<Resource::Image> reusedImg = Resource::ImageManager::get(reusedId);
		__BACKEND_CHECK(reusedImg->getRevision() > revBeforeRelease, "reused image revision must exceed previous revision");

		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ reusedImg, RECT{ 10, 10, 18, 18 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rb3;
		__BACKEND_CHECK(true == app.takeLastReadback(rb3), "expected reused-id blue readback");
		__BACKEND_CHECK(true == PixelsEqual(blue, ReadPixel(rb3, 10, 10)), "reused id (10,10) must be Blue");
		__BACKEND_CHECK(true == PixelsEqual(blue, ReadPixel(rb3, 12, 13)), "reused id (12,13) must be Blue (not stale Green)");

		// 4. Dimension change on the same id: 8x8 -> 12x6 Magenta.
		PopulateSolidImage(*reusedImg, 12, 6, 255, 0, 255, 255);
		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ reusedImg, RECT{ 10, 10, 22, 16 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rb4;
		__BACKEND_CHECK(true == app.takeLastReadback(rb4), "expected resized-image magenta readback");
		__BACKEND_CHECK(true == PixelsEqual(magenta, ReadPixel(rb4, 20, 14)), "12x6 Magenta pixel (10,4) at screen (20,14) must be Magenta");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb4, 22, 15)), "outside right edge of 12x6 image must be black");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb4, 10, 16)), "outside bottom edge of 12x6 image must be black");

		// 5. ImageManager::clear() and re-allocating the same id (1) with Cyan 8x8.
		const unsigned __int64 revBeforeClear = reusedImg->getRevision();
		Resource::ImageManager::clear();
		const size_t clearedId = CreateManagedSolidImage(8, 8, 0, 255, 255, 255);
		__BACKEND_CHECK(reusedId == clearedId, "expected id reuse after ImageManager::clear()");
		Framework::ObserverPtr<Resource::Image> clearedImg = Resource::ImageManager::get(clearedId);
		__BACKEND_CHECK(clearedImg->getRevision() > revBeforeClear, "post-clear revision must exceed pre-clear revision");

		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ clearedImg, RECT{ 10, 10, 18, 18 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rb5;
		__BACKEND_CHECK(true == app.takeLastReadback(rb5), "expected post-clear cyan readback");
		__BACKEND_CHECK(true == PixelsEqual(cyan, ReadPixel(rb5, 10, 10)), "post-clear id must render Cyan");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb5, 20, 10)), "pixel (20,10) beyond 8x8 Cyan must return to black after 12x6 Magenta");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}
		app.stopRendering();
		return true;
	}

	bool TestFailedPresentDiscardAndLifetime()
	{
		const char* testName = "testFailedPresentDiscardAndLifetime";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);
		const PixelRgba black{ 0, 0, 0, 255 };
		const PixelRgba blue{ 0, 0, 255, 255 };

		CTestD3D12App app(hInstance, 160, 120);

		// Phase 1: Failed present before initialize() must discard Image A before it is destroyed.
		std::unique_ptr<Resource::Image> imgA = std::make_unique<Resource::Image>();
		imgA->setId(90001);
		PopulateSolidImage(*imgA, 16, 16, 0, 255, 0, 255);
		Framework::ObserverPtr<Resource::Image> obsA(imgA);

		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ obsA, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord preInitFailRec = app.lastFrameTiming();
		if (!CheckTimingRecordFailed(testName, preInitFailRec))
		{
			return false;
		}

		// Destroy Image A completely before initializing the same app instance.
		imgA.reset();

		app.initialize();

		std::unique_ptr<Resource::Image> imgB = std::make_unique<Resource::Image>();
		imgB->setId(90002);
		PopulateSolidImage(*imgB, 16, 16, 0, 0, 255, 255);
		Framework::ObserverPtr<Resource::Image> obsB(imgB);

		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ obsB, RECT{ 40, 40, 56, 56 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord recoverPreRec = app.lastFrameTiming();
		if (!CheckTimingRecordSucceeded(testName, recoverPreRec, &preInitFailRec.presentCallEndTime))
		{
			return false;
		}

		Rendering::ReadbackImage rb1;
		__BACKEND_CHECK(true == app.takeLastReadback(rb1), "expected pre-init recovery readback");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb1, 12, 12)), "discarded pre-init Image A position (12,12) must remain black");
		__BACKEND_CHECK(true == PixelsEqual(blue, ReadPixel(rb1, 42, 42)), "Image B position (42,42) must be Blue");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}

		// Phase 2: Failed present after stopRendering() must discard Image C before it is destroyed.
		app.stopRendering();
		std::unique_ptr<Resource::Image> imgC = std::make_unique<Resource::Image>();
		imgC->setId(90003);
		PopulateSolidImage(*imgC, 16, 16, 0, 255, 0, 255);
		Framework::ObserverPtr<Resource::Image> obsC(imgC);

		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ obsC, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord stoppedFailRec = app.lastFrameTiming();
		if (!CheckTimingRecordFailed(testName, stoppedFailRec))
		{
			return false;
		}

		imgC.reset();

		app.destroyWindowForTest();
		app.initialize();

		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ obsB, RECT{ 60, 40, 76, 56 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord recoverStopRec = app.lastFrameTiming();
		if (!CheckTimingRecordSucceeded(testName, recoverStopRec, &stoppedFailRec.presentCallEndTime))
		{
			return false;
		}

		Rendering::ReadbackImage rb2;
		__BACKEND_CHECK(true == app.takeLastReadback(rb2), "expected post-stop recovery readback");
		__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb2, 12, 12)), "discarded post-stop Image C position (12,12) must remain black");
		__BACKEND_CHECK(true == PixelsEqual(blue, ReadPixel(rb2, 62, 42)), "Image B position (62,42) must be Blue");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}
		app.stopRendering();
		return true;
	}

	bool TestBuiltInAsciiDebugText()
	{
		const char* testName = "testBuiltInAsciiDebugText";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);

		CTestD3D12App app(hInstance, 256, 192);
		app.initialize();

		app.requestNextFrameReadback();
		app.beginFrame();
		app.drawDebugText(8, 8, L"AB\n\u4E2D");
		app.present();
		app.endFrame();
		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}

		Rendering::ReadbackImage rb;
		__BACKEND_CHECK(true == app.takeLastReadback(rb), "expected debug text readback");
		__BACKEND_CHECK(true == HasWhitePixelInRect(rb, 8, 8, 23, 23), "glyph 'A' cell must contain white pixels");
		__BACKEND_CHECK(true == HasWhitePixelInRect(rb, 24, 8, 39, 23), "glyph 'B' cell must contain white pixels");
		__BACKEND_CHECK(true == HasWhitePixelInRect(rb, 8, 24, 23, 39), "fallback glyph cell for U+4E2D must contain white pixels");

		const PixelRgba black{ 0, 0, 0, 255 };
		for (unsigned __int32 y = 8; y <= 23; ++y)
		{
			for (unsigned __int32 x = 48; x <= 63; ++x)
			{
				__BACKEND_CHECK(true == PixelsEqual(black, ReadPixel(rb, x, y)), "background cell [48..63, 8..23] must stay black");
			}
		}

		// Render all printable ASCII 0x20..0x7E in a multi-line string without crashing.
		std::wstring allAscii;
		__int32 colCount = 0;
		for (wchar_t ch = 0x20; ch <= 0x7E; ++ch)
		{
			allAscii.push_back(ch);
			++colCount;
			if (12 == colCount)
			{
				allAscii.push_back(L'\n');
				colCount = 0;
			}
		}

		app.requestNextFrameReadback();
		app.beginFrame();
		app.drawDebugText(8, 8, allAscii);
		app.present();
		app.endFrame();
		if (!CheckTimingRecordSucceeded(testName, app.lastFrameTiming(), nullptr))
		{
			return false;
		}
		Rendering::ReadbackImage rbAll;
		__BACKEND_CHECK(true == app.takeLastReadback(rbAll), "expected full-ASCII readback");
		__BACKEND_CHECK(true == HasWhitePixelInRect(rbAll, 8, 8, 200, 140), "full-ASCII block must produce visible pixels");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}
		app.stopRendering();
		return true;
	}

	bool TestConcurrentTakeLastReadback()
	{
		const char* testName = "testConcurrentTakeLastReadback";
		const HINSTANCE hInstance = GetModuleHandleW(nullptr);

		CTestD3D12App app(hInstance, 160, 120);
		app.initialize();

		std::atomic<bool> done{ false };
		std::atomic<bool> invalidCapture{ false };
		std::atomic<unsigned __int64> captureCount{ 0 };

		std::thread reader([&app, &done, &invalidCapture, &captureCount] ()
		{
			while (!done.load(std::memory_order_acquire))
			{
				Rendering::ReadbackImage localReadback;
				if (app.takeLastReadback(localReadback))
				{
					const size_t expectedBytes = 160u * 120u * 4u;
					if (160 != localReadback.width
						|| 120 != localReadback.height
						|| expectedBytes != localReadback.rgbaPixels.size())
					{
						invalidCapture.store(true, std::memory_order_release);
					}
					captureCount.fetch_add(1, std::memory_order_relaxed);
				}
				std::this_thread::yield();
			}
		});
		CScopeExit joinReader([&done, &reader] ()
		{
			done.store(true, std::memory_order_release);
			if (reader.joinable())
			{
				reader.join();
			}
		});

		bool presentOk = true;
		for (__int32 frame = 0; frame < 10; ++frame)
		{
			app.requestNextFrameReadback();
			app.beginFrame();
			app.present();
			app.endFrame();
			if (Rendering::FramePresentStatus::Succeeded != app.lastFrameTiming().status)
			{
				presentOk = false;
				break;
			}
		}

		done.store(true, std::memory_order_release);
		reader.join();
		std::cout << "CONCURRENT_READBACK captures=" << captureCount.load(std::memory_order_relaxed) << std::endl;

		__BACKEND_CHECK(true == presentOk, "all 10 frames must succeed during concurrent takeLastReadback()");
		__BACKEND_CHECK(false == invalidCapture.load(std::memory_order_acquire), "concurrent readback observed inconsistent dimensions or buffer size");

		if (!CheckDebugLayerClean(testName, app))
		{
			return false;
		}
		app.stopRendering();
		return true;
	}

	bool RunCase(const char* name, bool (*fn)())
	{
		const bool ok = fn();
		std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << std::endl;
		return ok;
	}
}

int main()
{
	try
	{
		Resource::ImageManager::initialize();
		CScopeExit imageManagerCleanup([] () { Resource::ImageManager::finalize(); });

		bool passed = true;
		passed = RunCase("testBackendSelectionAndFallbackChain", &TestBackendSelectionAndFallbackChain) && passed;
		passed = RunCase("testInitFailureCleanupAndPreInitPresent", &TestInitFailureCleanupAndPreInitPresent) && passed;
		passed = RunCase("testClearVSyncResizeAndExit", &TestClearVSyncResizeAndExit) && passed;
		passed = RunCase("testFenceStressAndDebugLayer", &TestFenceStressAndDebugLayer) && passed;
		passed = RunCase("testAsymmetricRgbaFixedRepeatStretch", &TestAsymmetricRgbaFixedRepeatStretch) && passed;
		passed = RunCase("testStraightAlphaBlending", &TestStraightAlphaBlending) && passed;
		passed = RunCase("testResourceIdReuseAndRevisionInvalidation", &TestResourceIdReuseAndRevisionInvalidation) && passed;
		passed = RunCase("testFailedPresentDiscardAndLifetime", &TestFailedPresentDiscardAndLifetime) && passed;
		passed = RunCase("testBuiltInAsciiDebugText", &TestBuiltInAsciiDebugText) && passed;
		passed = RunCase("testConcurrentTakeLastReadback", &TestConcurrentTakeLastReadback) && passed;

		std::cout << (passed ? "All backend tests passed." : "Backend tests failed.") << std::endl;
		return passed ? 0 : 1;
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
