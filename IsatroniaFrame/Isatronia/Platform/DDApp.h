//--------------------------------------------------------------------------------------
// File: DDApp.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "App.h"
#include "../Rendering/RenderingContext.h"

#include <utility>

namespace Isatronia::Windows
{
	class DDApp : public App, public Rendering::IRenderingContext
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

	protected:
		explicit DDApp(HINSTANCE _INSTANCE);
		DDApp(HINSTANCE _INSTANCE, std::unique_ptr<Rendering::IRenderBackend> _BACKEND);
		~DDApp() override = default;

		void update(const Framework::Timer& _TIMER) override;
		void onResize() override;
		bool initMainWindow() override;

	private:
		Rendering::RenderingContext _mContext;
	};
}
