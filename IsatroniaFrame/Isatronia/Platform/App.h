//--------------------------------------------------------------------------------------
// File: App.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "FramePacer.h"
#include "../Framework/Timer.h"
#include "../Memory/Factory.h"
#include "../Rendering/RenderingContext.h"

#include <Windows.h>

#include <functional>
#include <memory>
#include <string>

#define CLIENT_WIDTH        1920
#define CLIENT_HEIGHT       1080
#define CLIENT_BPP          32
#define CLIENT_FRAMERATE    60
#define WINDOW_CAPTION      L"Isatronia Application"

namespace Isatronia::Windows
{
	using KeyDownEventRecall = std::function<void(WPARAM, LPARAM)>;

	class App
	{
	public:
		App(const App&) = delete;
		App& operator=(const App&) = delete;

		[[nodiscard]] static App* getApp() { return _mApp; }
		[[nodiscard]] const Memory::IFRootFactory& factory() const noexcept { return _mFactory; }
		[[nodiscard]] HINSTANCE getAppInst() const { return _mhAppInst; }
		[[nodiscard]] HWND getMainWnd() const { return _mhMainWnd; }
		[[nodiscard]] float getAspectRatio() const;
		void setSmokeTest(bool _ENABLED) { mSmokeTest = _ENABLED; }
		void setFrameRate(unsigned __int32 _FPS);
		[[nodiscard]] unsigned __int32 getFrameRate() const;
		[[nodiscard]] const FramePacer& getFramePacer() const;

		/// Borrow the same context across stops and reinitialization. App owns its lifetime.
		[[nodiscard]] Rendering::IRenderingContext& renderingContext() { return _mContext; }
		[[nodiscard]] const Rendering::IRenderingContext& renderingContext() const { return _mContext; }
		void stopRendering() noexcept;
		virtual void initialize();
		__int32 run();
		virtual LRESULT msgProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

	protected:
		App(HINSTANCE _INSTANCE, std::unique_ptr<Rendering::IRenderBackend> _BACKEND);
		virtual ~App();

		void shutdown() noexcept;
		void setPaused(bool paused);
		virtual void update(const Framework::Timer& _TIMER);
		virtual void draw(const Framework::Timer& _TIMER) = 0;

		virtual void onMouseDown(WPARAM, __int32, __int32) {}
		virtual void onMouseUp(WPARAM, __int32, __int32) {}
		virtual void onMouseMove(WPARAM, __int32, __int32) {}

	private:
		void initMainWindow();

	private:
		// Keep the manager alive until every dependent member is gone.
		Memory::IFMemory _mMemory;
		Memory::IFRootFactory _mFactory;

	protected:
		std::wstring mMainWndCaption = WINDOW_CAPTION;
		__int32 mClientWidth = CLIENT_WIDTH;
		__int32 mClientHeight = CLIENT_HEIGHT;
		bool mSmokeTest = false;

	private:
		static App* _mApp;
		HINSTANCE _mhAppInst;
		HWND _mhMainWnd = nullptr;
		bool _mAppPaused = false;
		bool _mDestroying = false;
		Framework::Timer _mTimer;
		FramePacer _mFramePacer{ CLIENT_FRAMERATE };
		Rendering::RenderingContext _mContext;
	};
}
