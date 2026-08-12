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
	using namespace Isatronia::Exception;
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
		void drawDebugText(int x, int y, const std::wstring& text) override;

		void* nativeWindowHandle() const override { return mhMainWnd; }

		bool supports(Isatronia::Rendering::BackendCapability cap) const override
		{
			return false; // DDraw supports only basic 2D
		}

	protected:
		bool InitDDraw();
		void InitializeDrawStrategies();

		virtual void Update(const Timer& Timer);
		// Attach a Clipper to the BackBufferSurface, using mClipperRECTQue
		virtual LPDIRECTDRAWCLIPPER DDrawAttachClipper();

		void PlotPixel(DDSURFACEDESC2& ddsd, int x, int y, int r, int g = -1, int b = -1, int a = 0);

		RGBInfo GetPixelRGB(int x, int y) const;
		bool CreatSwapChain();

		DDSURFACEDESC2 GetDDSD() { return mDDSD; };

		void renderTargetWithTiling(const Isatronia::Rendering::RenderCommand2D& target);
		void startRendering();
		void stopRendering();

		//override:
		virtual void OnResize()override;
		virtual void Initialize()override;
		virtual bool InitMainWindow()override;
	public:
		void submitRenderTask(Isatronia::Rendering::RenderCommand2D&&);
	private:
		// WARNING - Must Run in Draw func!!!!
		int DrawImageToDDSurface(Image& ubmp, DDSURFACEDESC2 ddsd, const RECT SrcRect, const RECT DestRect, Isatronia::Rendering::ScaleMode drawMode);

	protected:
		using CoordCalculator = std::function<std::pair<int, int>(
			int dstX, int dstY,
			const RECT& srcRect, const RECT& dstRect
		)>;

		bool mFullScreenState;
		int mCurBackBuffer;
		static const int SwapChainBufferCount = 2;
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
		int mSurfaceBPP;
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
	};

	static std::pair<int, int> FixedModeCalculator(int dstX, int dstY,
		const RECT& srcRect, const RECT& dstRect);
	static std::pair<int, int> StretchModeCalculator(int dstX, int dstY,
		const RECT& srcRect, const RECT& dstRect);
	static std::pair<int, int> RepeatModeCalculator(int dstX, int dstY,
		const RECT& srcRect, const RECT& dstRect);
}
