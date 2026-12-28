//--------------------------------------------------------------------------------------
// File: D3D12App.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Direct3D 12 application class, sibling of DDApp.
// Implements IRenderingContext using D3D12Device, D3D12FrameRing, and D3D12Renderer.
//--------------------------------------------------------------------------------------
#pragma once

#include "App.h"

#include <Windows.h>

#include <atomic>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <vector>

#include "../Rendering/D3D12Device.h"
#include "../Rendering/D3D12Frame.h"
#include "../Rendering/D3D12Renderer.h"
#include "../Rendering/IRenderingContext.h"
#include "../Rendering/RenderTypes.h"

namespace Isatronia::Windows
{
	class D3D12App : public App, public Isatronia::Rendering::IRenderingContext
	{
	public:
		//------------------------------------------------------------------------------
		// IRenderingContext
		//------------------------------------------------------------------------------
		Isatronia::Rendering::BackendType backendType() const override;
		bool supports(Isatronia::Rendering::BackendCapability _CAP) const override;
		void* nativeWindowHandle() const override;
		void submit(Isatronia::Rendering::RenderCommand2D&& _CMD) override;
		void drawDebugText(__int32 _X, __int32 _Y, const std::wstring& _TEXT) override;
		void beginFrame() override;
		void present() override;
		Isatronia::Rendering::FrameTimingRecord lastFrameTiming() const override;
		[[nodiscard]] Isatronia::Rendering::ReadbackRequestResult requestNextFrameReadback() override;
		[[nodiscard]] bool takeLastReadback(Isatronia::Rendering::ReadbackImage& _OUT) override;

		//------------------------------------------------------------------------------
		// App overrides
		//------------------------------------------------------------------------------
		void initialize() override;
		bool initMainWindow() override;
		LRESULT msgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam) override;
		void onResize() override;
		void update(const Framework::Timer& _TIMER) override;

		//------------------------------------------------------------------------------
		// Lifecycle and inspection helpers
		//------------------------------------------------------------------------------
		void stopRendering();
		const Isatronia::Rendering::D3D12AdapterInfo& adapterInfo() const;
		bool isDebugLayerEnabled() const;
		bool hasInfoQueue() const;
		std::optional<unsigned __int64> debugLayerErrorCount() const;
		bool isInitialized() const;

	protected:
		explicit D3D12App(HINSTANCE hInstance);
		D3D12App(const D3D12App& res) = delete;
		D3D12App& operator=(const D3D12App& res) = delete;
		virtual ~D3D12App();

	private:
		void clearPendingFrameData();
		void recordPresentFailure(Framework::TimePoint _START, __int32 _ERR);

	private:
		Isatronia::Rendering::D3D12Device _mDevice;
		Isatronia::Rendering::D3D12FrameRing _mFrameRing;
		Isatronia::Rendering::D3D12Renderer _mRenderer;

		std::queue<Isatronia::Rendering::RenderCommand2D> _mRenderingTargets;
		std::vector<Isatronia::Rendering::DebugText2D> _mDebugTexts;
		std::mutex _mQueueMutex;
		std::atomic<bool> _mStopFlag{ false };

		bool _mCaptureNextReadback;
		std::atomic<bool> _mInitialized;

		unsigned __int64 _mFrameCounter;
		Framework::TimePoint _mCurrentFrameStartTime;
		bool _mHasFrameStartTime;
		Isatronia::Rendering::FrameTimingRecord _mLastFrameTiming;

		Isatronia::Rendering::ReadbackImage _mLastReadback;
		bool _mHasLastReadback;
	};
} // namespace Isatronia::Windows
