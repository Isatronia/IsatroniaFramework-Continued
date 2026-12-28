//--------------------------------------------------------------------------------------
// File: AppLifecycleTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Support/TestApps.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
	using Isatronia::TestSupport::TestApp;
	namespace Rendering = Isatronia::Rendering;

	struct LifecycleTrace
	{
		HWND window = nullptr;
		unsigned __int32 width = 0;
		unsigned __int32 height = 0;
		unsigned __int32 starts = 0;
		unsigned __int32 resizes = 0;
		bool stoppedWithWindow = false;
	};

	class ObservedDevice final : public Rendering::D3D12Backend
	{
	public:
		explicit ObservedDevice(LifecycleTrace& _TRACE, bool _FAIL = false)
			: _mTrace(_TRACE), _mFail(_FAIL)
		{
		}

		void initialize(void* _WINDOW, unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT) override
		{
			++_mTrace.starts;
			_mTrace.window = static_cast<HWND>(_WINDOW);
			_mTrace.width = _WIDTH;
			_mTrace.height = _HEIGHT;
			D3D12Backend::initialize(_mFail ? nullptr : _WINDOW, _WIDTH, _HEIGHT);
		}

		void resize(unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT) override
		{
			++_mTrace.resizes;
			D3D12Backend::resize(_WIDTH, _HEIGHT);
		}

		void stop() noexcept override
		{
			if (isAvailable())
			{
				_mTrace.stoppedWithWindow = 0 != IsWindow(_mTrace.window);
			}
			D3D12Backend::stop();
		}

	private:
		LifecycleTrace& _mTrace;
		bool _mFail;
	};

	class SizedApp final : public TestApp
	{
	public:
		SizedApp(HINSTANCE _INSTANCE, LifecycleTrace& _TRACE, bool _FAIL = false)
			: TestApp(_INSTANCE, std::make_unique<ObservedDevice>(_TRACE, _FAIL))
		{
			mClientWidth = 320;
			mClientHeight = 200;
		}
	};
}

TEST(AppLifecycle, D3D12WindowFailurePrecedesDeviceInitialization)
{
	LifecycleTrace trace;
	SizedApp app(nullptr, trace);
	try
	{
		app.initialize();
		FAIL() << "Missing window initialization failure";
	}
	catch (const std::runtime_error& error)
	{
		EXPECT_NE(std::string::npos, std::string(error.what()).find("window"));
	}
	EXPECT_EQ(0U, trace.starts);
	EXPECT_EQ(nullptr, app.getMainWnd());
	EXPECT_THROW(app.run(), std::logic_error);
}

TEST(AppLifecycle, D3D12DeviceFailureReleasesWindowWithoutFallback)
{
	LifecycleTrace trace;
	SizedApp app(GetModuleHandleW(nullptr), trace, true);
	try
	{
		app.initialize();
		FAIL() << "Missing D3D12 initialization failure";
	}
	catch (const std::runtime_error& error)
	{
		EXPECT_NE(std::string::npos, std::string(error.what()).find("D3D12 device"));
	}
	EXPECT_EQ(1U, trace.starts);
	EXPECT_NE(nullptr, trace.window);
	EXPECT_FALSE(IsWindow(trace.window));
	EXPECT_EQ(nullptr, app.getMainWnd());
	EXPECT_EQ(nullptr, app.renderingContext().nativeWindowHandle());
	EXPECT_EQ(Rendering::BackendType::D3D12, app.backendType());
	EXPECT_THROW(app.run(), std::logic_error);
}

TEST(AppLifecycle, D3D12ClientSizeMoveAndTeardownOrder)
{
	LifecycleTrace trace;
	{
		SizedApp app(GetModuleHandleW(nullptr), trace);
		app.initialize();
		EXPECT_EQ(trace.window, app.getMainWnd());
		EXPECT_EQ(trace.window, app.renderingContext().nativeWindowHandle());
		RECT client{};
		ASSERT_TRUE(GetClientRect(trace.window, &client));
		EXPECT_EQ(320, client.right);
		EXPECT_EQ(200, client.bottom);
		EXPECT_EQ(320U, trace.width);
		EXPECT_EQ(200U, trace.height);
		const unsigned __int32 previous = trace.resizes;
		app.triggerMove(80, 40);
		EXPECT_EQ(previous, trace.resizes);
		app.triggerResize(240, 180);
		EXPECT_EQ(previous + 1, trace.resizes);
		EXPECT_FALSE(trace.stoppedWithWindow);
	}
	EXPECT_TRUE(trace.stoppedWithWindow);
	EXPECT_FALSE(IsWindow(trace.window));
	EXPECT_EQ(nullptr, TestApp::getApp());
}
