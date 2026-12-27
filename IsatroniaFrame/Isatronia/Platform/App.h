//--------------------------------------------------------------------------------------
// File: App.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <iostream>
#include <cassert>
#include <wrl.h>
#include <queue>
#include <functional>

#include "FramePacer.h"
#include "../Framework/Timer.h"
#include "../Resource/Image.h"
#include "../Exceptions/Exception.h"
#include "../Rendering/IRenderingContext.h"

// defines: Change these settings to control your App.
#define CLIENT_WIDTH		1920
#define CLIENT_HEIGHT		1080
#define CLIENT_BPP			32
#define CLIENT_FRAMERATE	60
#define WINDOW_CAPTION		L"Isatronia Application"

// Here is Class definiation
namespace Isatronia::Windows {
	using KeyDownEventRecall = std::function<void(WPARAM, LPARAM)>;

	class App
	{
	protected:

		static App* mApp;

		HINSTANCE	mhAppInst;
		HWND		mhMainWnd;

		bool		mAppPaused;
		bool		mMinimized;
		bool		mMaximized;
		bool		mResizeing;

		Framework::Timer mTimer;

		RECT	mClientRect;

		std::wstring mMainWndCaption;
		__int32 mClientWidth;
		__int32 mClientHeight;
		__int32 mClientBPP;
		FramePacer mFramePacer;
		bool mSmokeTest;
		bool mDestroying;

		//------------------------------------------------------------------------------
		// Abstract rendering context (set by subclass in initialize)
		//------------------------------------------------------------------------------
		Isatronia::Rendering::IRenderingContext* mRenderingContext;


		// constructor and destructor
	protected:
		App(HINSTANCE hInstance);
		App(const App& res) = delete;
		App& operator=(const App& res) = delete;
		virtual ~App();

	public:
		// get pointer 2 this App class
		static App* getApp();
		// get this app's instance
		HINSTANCE			getAppInst();
		HWND				getMainWnd();
		float				getAspectRatio();
		void				setSmokeTest(bool enabled);
		void				setFrameRate(unsigned __int32 framerate);
		unsigned __int32	getFrameRate() const;
		const FramePacer&	getFramePacer() const;

		__int32 run();

		virtual void	initialize();
		virtual LRESULT msgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam);

	protected:

		void setPaused(bool paused);

		virtual bool initMainWindow();
		bool createCommandObjects();
		void flushCommandQueue();

		// Three func about window
		virtual void onResize();
		virtual void update(const Framework::Timer& Timer);
		virtual void draw(const Framework::Timer& Timer) = 0;

		// to be override for handling mouse input.
		virtual void onMouseDown(WPARAM btnState, __int32 x, __int32 y) { return; };
		virtual void onMouseUp(WPARAM btnState, __int32 x, __int32 y) { return; };
		virtual void onMouseMove(WPARAM btnState, __int32 x, __int32 y) { return; };
	};
}
