//--------------------------------------------------------------------------------------
// File: D3D12App.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "App.h"
#include "../Rendering/D3D12Backend.h"
#include "../Rendering/RenderingContext.h"

#include <utility>

namespace Isatronia::Windows
{
	class D3D12App : public App, public Rendering::IRenderingContext
	{
	public:
		// Transitional host until the common App owns the context.
		Rendering::BackendType backendType() const override { return _mContext.backendType(); }
		bool supports(Rendering::BackendCapability _CAP) const override { return _mContext.supports(_CAP); }
		void* nativeWindowHandle() const override { return _mContext.nativeWindowHandle(); }
		void submit(Rendering::RenderCommand2D&& _CMD) override { _mContext.submit(std::move(_CMD)); }
		void drawDebugText(__int32 _X, __int32 _Y, const std::wstring& _TEXT) override
		{
			_mContext.drawDebugText(_X, _Y, _TEXT);
		}
		void beginFrame() override { _mContext.beginFrame(); }
		void present() override { _mContext.present(); }
		void endFrame() override { _mContext.endFrame(); }
		Rendering::FrameTimingRecord lastFrameTiming() const override { return _mContext.lastFrameTiming(); }
		[[nodiscard]] Rendering::ReadbackRequestResult requestNextFrameReadback() override
		{
			return _mContext.requestNextFrameReadback();
		}
		[[nodiscard]] bool takeLastReadback(Rendering::ReadbackImage& _OUT) override
		{
			return _mContext.takeLastReadback(_OUT);
		}
		void stopRendering() { _mContext.stop(); }

		void initialize() override;
		bool initMainWindow() override;
		LRESULT msgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam) override;
		void onResize() override;
		void update(const Framework::Timer& _TIMER) override;

		const Rendering::D3D12AdapterInfo& adapterInfo() const { return _mBackend.adapterInfo(); }
		bool isDebugLayerEnabled() const { return _mBackend.isDebugLayerEnabled(); }
		bool hasInfoQueue() const { return _mBackend.hasInfoQueue(); }
		std::optional<unsigned __int64> debugLayerErrorCount() const { return _mBackend.debugLayerErrorCount(); }
		bool isInitialized() const { return _mBackend.isAvailable(); }

	protected:
		explicit D3D12App(HINSTANCE _INSTANCE);
		~D3D12App() override = default;

	private:
		D3D12App(HINSTANCE _INSTANCE, std::unique_ptr<Rendering::D3D12Backend> _BACKEND);
		Rendering::D3D12Backend& _mBackend;
		Rendering::RenderingContext _mContext;
	};
}
