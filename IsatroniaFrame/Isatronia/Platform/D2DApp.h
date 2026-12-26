//--------------------------------------------------------------------------------------
// File: D2DApp.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Direct2D-based application class, sibling of DDApp.
// Implements IRenderingContext for modern 2D rendering.
//--------------------------------------------------------------------------------------
#pragma once

#include "App.h"
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <functional>
#include <string>
#include <vector>

#include "../Exceptions/Exception.h"
#include "../Resource/Image.h"
#include "../Resource/RGBInfo.h"
#include "../Rendering/RenderTypes.h"
#include "../Rendering/IRenderingContext.h"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace Isatronia::Windows
{
	using Isatronia::Resource::Image;
	using Isatronia::Resource::RGBInfo;
	using Isatronia::Resource::RGBAInfo;

	class D2DApp : public App, public Isatronia::Rendering::IRenderingContext
	{
	protected:
		static D2DApp* getAPP() { return dynamic_cast<D2DApp*>(mApp); };

		D2DApp(HINSTANCE hInstance);
		D2DApp(const D2DApp& res) = delete;
		D2DApp& operator=(const D2DApp& res) = delete;
		virtual ~D2DApp();

		//------------------------------------------------------------------------------
		// IRenderingContext
		//------------------------------------------------------------------------------
	public:
		void submit(Isatronia::Rendering::RenderCommand2D&& cmd) override
		{
			submitRenderTask(std::move(cmd));
		}

		void beginFrame() override;
		void present() override { startRendering(); }
		void drawDebugText(__int32 x, __int32 y, const std::wstring& text) override;

		void* nativeWindowHandle() const override { return mhMainWnd; }
		Isatronia::Rendering::FrameTimingRecord lastFrameTiming() const override;

		Isatronia::Rendering::BackendType backendType() const override
		{
			return Isatronia::Rendering::BackendType::D2D;
		}

		bool supports(Isatronia::Rendering::BackendCapability cap) const override
		{
			// D2D supports alpha blending and HW acceleration
			switch (cap)
			{
			case Isatronia::Rendering::BackendCapability::HardwareAcceleration:
			case Isatronia::Rendering::BackendCapability::AlphaBlending:
				return true;
			default:
				return false;
			}
		}

		//------------------------------------------------------------------------------
		// Direct2D initialization
		//------------------------------------------------------------------------------
		bool initD2D();
		bool createD2DResources();

		//------------------------------------------------------------------------------
		// Rendering pipeline
		//------------------------------------------------------------------------------
		virtual void update(const Framework::Timer& Timer) override;

		/// Process the render queue: begin D2D draw, render all targets, end + present
		void startRendering();

		/// Flush queues and release all D2D resources
		void stopRendering();

		/// Convert an engine Image to/from a cached D2D bitmap
		ID2D1Bitmap* getOrCreateBitmap(const Framework::ObserverPtr<Image>& image);

		/// Draw a bitmap onto the render target according to the chosen plot mode
		void drawBitmapForMode(
			ID2D1Bitmap* bitmap,
			const RECT& srcRect,
			const RECT& dstRect,
			Isatronia::Rendering::ScaleMode mode
		);

		//------------------------------------------------------------------------------
		// App overrides
		//------------------------------------------------------------------------------
		virtual void onResize() override;
		virtual void initialize() override;
		virtual bool initMainWindow() override;

	public:
		/// Push a rendering target onto the draw queue (thread-safe)
		void submitRenderTask(Isatronia::Rendering::RenderCommand2D&& target);

	private:
		void clearPendingFrameData();

	protected:
		//------------------------------------------------------------------------------
		// Direct2D objects
		//------------------------------------------------------------------------------
		ID2D1Factory*           mD2DFactory;
		ID2D1HwndRenderTarget*  mRenderTarget;
		IDWriteFactory*         mDWriteFactory;
		IWICImagingFactory*     mWICFactory;
		ID2D1SolidColorBrush*   mTextBrush;
		IDWriteTextFormat*      mTextFormat;

		//------------------------------------------------------------------------------
		// Bitmap cache (Image ID -> D2D bitmap)
		//------------------------------------------------------------------------------
		std::unordered_map<size_t, ID2D1Bitmap*> mBitmapCache;

		//------------------------------------------------------------------------------
		// Rendering queue
		//------------------------------------------------------------------------------
		std::queue<Isatronia::Rendering::RenderCommand2D> mRenderingTargets;
		std::vector<Isatronia::Rendering::DebugText2D> mDebugTexts;
		std::mutex                     mQueueMutex;
		std::atomic<bool>              mStopFlag{ false };

		//------------------------------------------------------------------------------
		// DPI
		//------------------------------------------------------------------------------
		float mDpiX;
		float mDpiY;

		//------------------------------------------------------------------------------
		// COM initialization state
		//------------------------------------------------------------------------------
		bool mComInitialized;

		//------------------------------------------------------------------------------
		// Host software frame timing
		//------------------------------------------------------------------------------
		unsigned __int64 mFrameCounter;
		Framework::TimePoint mCurrentFrameStartTime;
		bool mHasFrameStartTime;
		Isatronia::Rendering::FrameTimingRecord mLastFrameTiming;
	};

} // namespace Isatronia::Windows
