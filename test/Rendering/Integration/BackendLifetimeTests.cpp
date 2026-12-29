//--------------------------------------------------------------------------------------
// File: BackendLifetimeTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/D3D12Backend.h"
#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/SyntheticImageBuilder.h"
#include "Support/TestApps.h"

#include <memory>
#include <utility>

namespace
{
	using Isatronia::Rendering::D3D12Backend;
	using Isatronia::Rendering::DDBackend;
	using Isatronia::Rendering::FrameTimingRecord;
	using Isatronia::Rendering::ReadbackImage;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderingContext;
	using Isatronia::Resource::ImageManager;
	using Isatronia::TestSupport::CreateManagedSolidImage;
	using Isatronia::TestSupport::PixelRgba;
	using Isatronia::TestSupport::PixelsEqual;
	using Isatronia::TestSupport::ReadPixel;
	using Isatronia::TestSupport::ScopedImageManager;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::TimingRecordFailed;
	using Isatronia::TestSupport::TimingRecordSucceeded;

	class InterruptedDDraw final : public DDBackend
	{
	protected:
		HRESULT presentSurface(IDirectDrawSurface7& _TARGET, RECT _DEST, IDirectDrawSurface7& _SOURCE, RECT _SRC) override
		{
			return 2 == ++_mCalls ? E_ABORT : DDBackend::presentSurface(_TARGET, _DEST, _SOURCE, _SRC);
		}

	private:
		unsigned __int32 _mCalls = 0;
	};

	class InterruptedD3D12 final : public D3D12Backend
	{
	protected:
		HRESULT presentVSync() override
		{
			return 2 == ++_mCalls ? E_ABORT : D3D12Backend::presentVSync();
		}

	private:
		unsigned __int32 _mCalls = 0;
	};

	constexpr PixelRgba g_black{ 0, 0, 0, 255 };

	void CheckImage(RenderingContext& context, LONG column, PixelRgba color)
	{
		ReadbackImage image;
		ASSERT_TRUE(context.takeLastReadback(image));
		ASSERT_EQ(context.lastFrameTiming().frameIndex, image.frameIndex);
		ASSERT_EQ(12U, image.width);
		ASSERT_EQ(5U, image.height);
		ASSERT_EQ(12U * 5 * 4, image.rgbaPixels.size());
		for (LONG y = 0; y < 5; ++y)
		{
			for (LONG x = 0; x < 12; ++x)
			{
				const PixelRgba expected = column == x && 2 == y ? color : g_black;
				ASSERT_TRUE(PixelsEqual(expected, ReadPixel(image, x, y))) << "x=" << x << " y=" << y;
			}
		}
		EXPECT_FALSE(context.takeLastReadback(image));
		EXPECT_EQ(context.lastFrameTiming().frameIndex, image.frameIndex);
	}

	void CheckLifetime(std::unique_ptr<Isatronia::Rendering::IRenderBackend> backend)
	{
		ScopedImageManager images;
		const HWND window = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP,
			0, 0, 12, 5, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		ASSERT_NE(nullptr, window);
		ScopeExit destroy([window]() { DestroyWindow(window); });
		RenderingContext context(std::move(backend));
		context.initialize(window, 12, 5);
		FrameTimingRecord previous = context.lastFrameTiming();
		ASSERT_EQ(0ULL, previous.frameIndex);
		const auto finish = [&](HRESULT _HR)
		{
			context.endFrame();
			const FrameTimingRecord record = context.lastFrameTiming();
			EXPECT_EQ(previous.frameIndex + 1, record.frameIndex);
			EXPECT_LE(previous.presentCallEndTime, record.frameStartTime);
			EXPECT_EQ(_HR, record.errorCode);
			EXPECT_TRUE(S_OK == _HR ? TimingRecordSucceeded(record) : TimingRecordFailed(record));
			previous = record;
		};

		// Leave the first capture unread. Reuse its slot for a different pixel on the failed attempt.
		const size_t id = CreateManagedSolidImage(1, 1, 255, 0, 0, 255);
		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.submit({ ImageManager::get(id), { 1, 2, 2, 3 } });
		context.present();
		ImageManager::release(id);
		finish(S_OK);

		ASSERT_EQ(id, CreateManagedSolidImage(1, 1, 0, 255, 0, 255));
		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.submit({ ImageManager::get(id), { 3, 2, 4, 3 } });
		context.present();
		ImageManager::release(id);
		ASSERT_EQ(nullptr, ImageManager::get(id).get());
		ReadbackImage stale;
		EXPECT_FALSE(context.takeLastReadback(stale));

		// This command and request cross the cutoff, even for the deferred DDraw failure.
		ASSERT_EQ(id, CreateManagedSolidImage(1, 1, 0, 0, 255, 255));
		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.submit({ ImageManager::get(id), { 5, 2, 6, 3 } });
		finish(E_ABORT);
		EXPECT_FALSE(context.takeLastReadback(stale));
		context.beginFrame();
		context.present();
		ImageManager::release(id);
		finish(S_OK);
		ASSERT_NO_FATAL_FAILURE(CheckImage(context, 5, { 0, 0, 255, 255 }));

		// Stop with an unread result and a queued image. Refill its slot before restarting.
		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.present();
		finish(S_OK);
		ASSERT_EQ(id, CreateManagedSolidImage(1, 1, 255, 255, 0, 255));
		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.submit({ ImageManager::get(id), { 7, 2, 8, 3 } });
		context.stop();
		ImageManager::release(id);
		context.endFrame();
		EXPECT_EQ(4ULL, context.lastFrameTiming().frameIndex);
		EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
		EXPECT_FALSE(context.takeLastReadback(stale));

		// Restart directly. A stopped present here would drain a mistakenly retained batch.
		ASSERT_EQ(id, CreateManagedSolidImage(1, 1, 255, 0, 255, 255));
		context.initialize(window, 12, 5);
		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.present();
		finish(S_OK);
		ASSERT_NO_FATAL_FAILURE(CheckImage(context, -1, g_black));

		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.submit({ ImageManager::get(id), { 9, 2, 10, 3 } });
		context.present();
		ImageManager::release(id);
		finish(S_OK);
		ASSERT_NO_FATAL_FAILURE(CheckImage(context, 9, { 255, 0, 255, 255 }));
		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.present();
		finish(S_OK);
		ASSERT_NO_FATAL_FAILURE(CheckImage(context, -1, g_black));

		context.stop();
		context.beginFrame();
		context.present();
		finish(E_FAIL);
		EXPECT_EQ(previous.presentCallStartTime, previous.presentCallEndTime);
		EXPECT_EQ(8ULL, previous.frameIndex);
	}
}

TEST(DDrawLifetime, ReusesReleasedSlotAcrossFailureAndStop)
{
	CheckLifetime(std::make_unique<InterruptedDDraw>());
}

TEST(D3D12Lifetime, ReusesReleasedSlotAcrossFailureAndStop)
{
	CheckLifetime(std::make_unique<InterruptedD3D12>());
}
