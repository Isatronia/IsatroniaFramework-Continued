//--------------------------------------------------------------------------------------
// File: DDApp.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "App.h"

#include <ddraw.h>
#include <functional>
#include <string>
#include <vector>

#include "../Exceptions/Exception.h"
#include "../Resource/Image.h"
#include "../Resource/RGBInfo.h"
#include "../Rendering/RenderTypes.h"
#include "../Rendering/IRenderingContext.h"

#pragma comment(lib,"ddraw.lib")
#pragma comment(lib, "dxguid.lib")

namespace Isatronia::Windows
{
	using Isatronia::Resource::Image;
	using Isatronia::Resource::RGBInfo;

	class DDApp : public App, public Isatronia::Rendering::IRenderingContext
	{
	protected:
		static DDApp* getAPP() { return dynamic_cast<DDApp*>( mApp ); };

		DDApp(HINSTANCE hInstance);
		DDApp(const DDApp& res) = delete;
		DDApp& operator=(const DDApp& res) = delete;
		virtual ~DDApp();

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
		void endFrame() override;
		void drawDebugText(__int32 x, __int32 y, const std::wstring& text) override;

		void* nativeWindowHandle() const override { return mhMainWnd; }
		Isatronia::Rendering::FrameTimingRecord lastFrameTiming() const override;
		[[nodiscard]] Isatronia::Rendering::ReadbackRequestResult requestNextFrameReadback() override;
		[[nodiscard]] bool takeLastReadback(Isatronia::Rendering::ReadbackImage& _OUT) override;

		Isatronia::Rendering::BackendType backendType() const override
		{
			return Isatronia::Rendering::BackendType::DDraw;
		}

		bool supports(Isatronia::Rendering::BackendCapability cap) const override
		{
			return false; // DDraw supports only basic 2D
		}

	protected:
		bool initDDraw();
		void initializeDrawStrategies();

		virtual void update(const Framework::Timer& Timer);
		// Attach a Clipper to the BackBufferSurface, using mClipperRECTQue
		virtual LPDIRECTDRAWCLIPPER ddrawAttachClipper();

		void plotPixel(DDSURFACEDESC2& ddsd, __int32 x, __int32 y, __int32 r, __int32 g = -1, __int32 b = -1, __int32 a = 0);

		RGBInfo getPixelRGB(__int32 x, __int32 y) const;
		bool createSwapChain();

		DDSURFACEDESC2 getDDSD() { return mDDSD; };

		void renderTargetWithTiling(const Isatronia::Rendering::RenderCommand2D& target);
		void startRendering();
		void stopRendering();

		//override:
		virtual void onResize()override;
		virtual void initialize()override;
		virtual bool initMainWindow()override;
	public:
		void submitRenderTask(Isatronia::Rendering::RenderCommand2D&&);
	private:
		void clearPendingFrameData();
		void recordFrameFailure(Isatronia::Rendering::FrameTimingRecord& record, __int32 errorCode);
		// WARNING - Must run in Draw func!!!!
		__int32 drawImageToDDSurface(Image& ubmp, DDSURFACEDESC2 ddsd, const RECT SrcRect, const RECT DestRect, Isatronia::Rendering::ScaleMode drawMode);

	private:
		std::atomic<bool> _mSurfaceAvailable{ false };

	protected:
		using CoordCalculator = std::function<std::pair<__int32, __int32>(
			__int32 dstX, __int32 dstY,
			const RECT& srcRect, const RECT& dstRect
		)>;

		bool mFullScreenState;
		__int32 mCurBackBuffer;
		static const __int32 SwapChainBufferCount = 2;
		// Pointer to Direct Draw 7
		LPDIRECTDRAW7 mDD7;
		// Pointer to DD Surface, primary and backbuffer
		LPDIRECTDRAWSURFACE7	mlpDDSurefacePrimary;
		LPDIRECTDRAWSURFACE7	mlpDDSurefaceBackBuffer;
		// Pointer to clipper
		LPDIRECTDRAWCLIPPER		mlpDDClipper;
		// Surface Desc
		DDSURFACEDESC2	mDDSD;
		// Pixel format
		DDPIXELFORMAT	mDDPF;

		// always save depth of Surface to make sure u r using the right fn. to paint.
		__int32 mSurfaceBPP;
		bool mFrameLocked;

		std::queue<RECT> mClipperRECTQue;
		std::unordered_map<Isatronia::Rendering::ScaleMode, CoordCalculator> m_drawStrategies;

		//------------------------------------------------------------------------------
		// Rendering
		//------------------------------------------------------------------------------
		std::queue<Isatronia::Rendering::RenderCommand2D> mRenderingTargets;
		std::vector<Isatronia::Rendering::DebugText2D> mDebugTexts;
		std::mutex mQueueMutex;
		std::atomic<bool> mStopFlag{ false };

		//------------------------------------------------------------------------------
		// Host software frame timing
		//------------------------------------------------------------------------------
		unsigned __int64 mFrameCounter;
		Framework::TimePoint mCurrentFrameStartTime;
		bool mHasFrameStartTime;
		bool mHasPendingPresentRecord;
		bool mFrameFinalized;
		HRESULT mFrameLockError;
		Isatronia::Rendering::FrameTimingRecord mPendingFrameTiming;
		Isatronia::Rendering::FrameTimingRecord mLastFrameTiming;
	};

	static std::pair<__int32, __int32> FixedModeCalculator(__int32 dstX, __int32 dstY,
		const RECT& srcRect, const RECT& dstRect);
	static std::pair<__int32, __int32> StretchModeCalculator(__int32 dstX, __int32 dstY,
		const RECT& srcRect, const RECT& dstRect);
	static std::pair<__int32, __int32> RepeatModeCalculator(__int32 dstX, __int32 dstY,
		const RECT& srcRect, const RECT& dstRect);
}
