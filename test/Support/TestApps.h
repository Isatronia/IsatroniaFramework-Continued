//--------------------------------------------------------------------------------------
// File: TestApps.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <Windows.h>

#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Isatronia/Platform/App.h"
#include "Isatronia/Rendering/D3D12Backend.h"
#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderTypes.h"

namespace Isatronia::TestSupport
{
	struct PixelRgba
	{
		unsigned __int8 r = 0;
		unsigned __int8 g = 0;
		unsigned __int8 b = 0;
		unsigned __int8 a = 0;
	};

	class TestApp : public Windows::App
	{
	public:
		explicit TestApp(HINSTANCE _INSTANCE, std::unique_ptr<Rendering::IRenderBackend> _BACKEND =
			std::make_unique<Rendering::DDBackend>())
			: App(_INSTANCE, std::move(_BACKEND))
		{
		}

		// Keep the original frame assertions concise while exercising the actual borrowed context.
		Rendering::BackendType backendType() const { return renderingContext().backendType(); }
		bool supports(Rendering::BackendCapability _CAP) const { return renderingContext().supports(_CAP); }
		void beginFrame() { renderingContext().beginFrame(); }
		void submit(Rendering::RenderCommand2D&& _CMD) { renderingContext().submit(std::move(_CMD)); }
		void drawDebugText(__int32 _X, __int32 _Y, const std::wstring& _TEXT)
		{
			renderingContext().drawDebugText(_X, _Y, _TEXT);
		}
		void present() { renderingContext().present(); }
		void endFrame() { renderingContext().endFrame(); }
		Rendering::FrameTimingRecord lastFrameTiming() const { return renderingContext().lastFrameTiming(); }
		[[nodiscard]] Rendering::ReadbackRequestResult requestNextFrameReadback()
		{
			return renderingContext().requestNextFrameReadback();
		}
		[[nodiscard]] bool takeLastReadback(Rendering::ReadbackImage& _OUT)
		{
			return renderingContext().takeLastReadback(_OUT);
		}

		void triggerResize(__int32 _W, __int32 _H, WPARAM _TYPE = SIZE_RESTORED)
		{
			SendMessageW(getMainWnd(), WM_SIZE, _TYPE, MAKELPARAM(static_cast<WORD>(_W), static_cast<WORD>(_H)));
		}

		void triggerMove(__int32 _X, __int32 _Y)
		{
			SendMessageW(getMainWnd(), WM_MOVE, 0, MAKELPARAM(static_cast<WORD>(_X), static_cast<WORD>(_Y)));
		}

		void reinitializeForTest()
		{
			shutdown();
			initialize();
		}

	protected:
		void draw(const Framework::Timer&) override {}
	};

	class TestD3D12App : public TestApp
	{
	private:
		// Capture a diagnostic reference before transferring ownership to App.
		struct Device
		{
			std::unique_ptr<Rendering::D3D12Backend> backend = std::make_unique<Rendering::D3D12Backend>();
			Rendering::D3D12Backend& diagnostics = *backend;
		};

		TestD3D12App(HINSTANCE _INSTANCE, __int32 _WIDTH, __int32 _HEIGHT, Device _DEVICE)
			: TestApp(_INSTANCE, std::move(_DEVICE.backend)), _mDevice(_DEVICE.diagnostics)
		{
			mClientWidth = _WIDTH;
			mClientHeight = _HEIGHT;
		}

	public:
		TestD3D12App(HINSTANCE _INSTANCE, __int32 _WIDTH = 160, __int32 _HEIGHT = 120)
			: TestD3D12App(_INSTANCE, _WIDTH, _HEIGHT, Device{})
		{
		}

		const Rendering::D3D12AdapterInfo& adapterInfo() const { return _mDevice.adapterInfo(); }
		bool isInitialized() const { return _mDevice.isAvailable(); }
		bool isDebugLayerEnabled() const { return _mDevice.isDebugLayerEnabled(); }
		bool hasInfoQueue() const { return _mDevice.hasInfoQueue(); }
		std::optional<unsigned __int64> debugLayerErrorCount() const { return _mDevice.debugLayerErrorCount(); }

	private:
		const Rendering::D3D12Backend& _mDevice;
	};

	using TestDDApp = TestApp;

	inline PixelRgba ReadPixel(
		const Isatronia::Rendering::ReadbackImage& _IMG,
		unsigned __int32 _X,
		unsigned __int32 _Y)
	{
		const size_t offset =
			(static_cast<size_t>(_Y) * static_cast<size_t>(_IMG.width) + static_cast<size_t>(_X)) * 4u;
		return PixelRgba{
			_IMG.rgbaPixels[offset + 0],
			_IMG.rgbaPixels[offset + 1],
			_IMG.rgbaPixels[offset + 2],
			_IMG.rgbaPixels[offset + 3]
		};
	}

	inline bool PixelsEqual(const PixelRgba& _A, const PixelRgba& _B)
	{
		return _A.r == _B.r && _A.g == _B.g && _A.b == _B.b && _A.a == _B.a;
	}

	inline bool PixelsNear(const PixelRgba& _A, const PixelRgba& _B, __int32 _TOL)
	{
		return std::abs(static_cast<__int32>(_A.r) - static_cast<__int32>(_B.r)) <= _TOL
			&& std::abs(static_cast<__int32>(_A.g) - static_cast<__int32>(_B.g)) <= _TOL
			&& std::abs(static_cast<__int32>(_A.b) - static_cast<__int32>(_B.b)) <= _TOL
			&& std::abs(static_cast<__int32>(_A.a) - static_cast<__int32>(_B.a)) <= _TOL;
	}

	inline bool ReadbackPixelEquals(
		const Isatronia::Rendering::ReadbackImage& img,
		unsigned __int32 x,
		unsigned __int32 y,
		unsigned __int8 r,
		unsigned __int8 g,
		unsigned __int8 b,
		unsigned __int8 a)
	{
		if (x >= img.width || y >= img.height)
		{
			return false;
		}
		const size_t offset =
			(static_cast<size_t>(y) * static_cast<size_t>(img.width) + static_cast<size_t>(x)) * 4u;
		if (offset + 3u >= img.rgbaPixels.size())
		{
			return false;
		}
		return r == img.rgbaPixels[offset + 0]
			&& g == img.rgbaPixels[offset + 1]
			&& b == img.rgbaPixels[offset + 2]
			&& a == img.rgbaPixels[offset + 3];
	}

	inline bool ReadbackRectAllBlack(
		const Isatronia::Rendering::ReadbackImage& img,
		unsigned __int32 x0,
		unsigned __int32 y0,
		unsigned __int32 x1,
		unsigned __int32 y1)
	{
		if (x0 >= x1 || y0 >= y1 || x1 > img.width || y1 > img.height)
		{
			return false;
		}
		for (unsigned __int32 y = y0; y < y1; ++y)
		{
			for (unsigned __int32 x = x0; x < x1; ++x)
			{
				if (!ReadbackPixelEquals(img, x, y, 0, 0, 0, 255))
				{
					return false;
				}
			}
		}
		return true;
	}

	inline bool HasWhitePixelInRect(
		const Isatronia::Rendering::ReadbackImage& img,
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

	inline bool IsDebugLayerClean(const TestD3D12App& app)
	{
#ifdef _DEBUG
		if (!app.hasInfoQueue())
		{
			return false;
		}
		const std::optional<unsigned __int64> errorCount = app.debugLayerErrorCount();
		return errorCount.has_value() && 0 == *errorCount;
#else
		(void)app;
		return true;
#endif
	}

	inline bool TimingRecordSucceeded(
		const Isatronia::Rendering::FrameTimingRecord& record,
		const Isatronia::Framework::TimePoint* prevEndTime = nullptr)
	{
		if (Isatronia::Rendering::FramePresentStatus::Succeeded != record.status)
		{
			return false;
		}
		if (0 != record.errorCode)
		{
			return false;
		}
		if (record.frameStartTime > record.presentCallStartTime)
		{
			return false;
		}
		if (record.presentCallStartTime > record.presentCallEndTime)
		{
			return false;
		}
		if (nullptr != prevEndTime && *prevEndTime > record.frameStartTime)
		{
			return false;
		}
		return true;
	}

	inline bool TimingRecordFailed(const Isatronia::Rendering::FrameTimingRecord& record)
	{
		return Isatronia::Rendering::FramePresentStatus::Failed == record.status
			&& 0 != record.errorCode
			&& record.frameStartTime <= record.presentCallStartTime
			&& record.presentCallStartTime <= record.presentCallEndTime;
	}

	inline std::string WideToUtf8(const std::wstring& _WS)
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
} // namespace Isatronia::TestSupport
