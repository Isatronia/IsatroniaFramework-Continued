//--------------------------------------------------------------------------------------
// File: D3D12LifecycleTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <stdexcept>

#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/SyntheticImageBuilder.h"
#include "Support/TestApps.h"

namespace
{
	namespace Framework = Isatronia::Framework;
	namespace Rendering = Isatronia::Rendering;
	namespace Resource = Isatronia::Resource;
	using Isatronia::TestSupport::CreateManagedSolidImage;
	using Isatronia::TestSupport::HasWhitePixelInRect;
	using Isatronia::TestSupport::IsDebugLayerClean;
	using Isatronia::TestSupport::PixelRgba;
	using Isatronia::TestSupport::PixelsEqual;
	using Isatronia::TestSupport::ReadPixel;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::ScopedImageManager;
	using Isatronia::TestSupport::TestD3D12App;
	using Isatronia::TestSupport::TimingRecordFailed;
	using Isatronia::TestSupport::TimingRecordSucceeded;
} // namespace

TEST(D3D12Lifecycle, InitFailureCleanupAndPreInitPresent)
{
	ScopedImageManager imageManager;
	const HINSTANCE hInstance = GetModuleHandleW(nullptr);

	// 0x0 client dimensions.
	{
		TestD3D12App app(hInstance, 0, 0);
		EXPECT_THROW(app.initialize(), std::runtime_error);
		EXPECT_FALSE(app.isInitialized());

		app.beginFrame();
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord rec = app.lastFrameTiming();
		EXPECT_TRUE(TimingRecordFailed(rec));
		EXPECT_EQ(1ULL, rec.frameIndex);
	}

	// Negative client dimensions.
	{
		TestD3D12App app(hInstance, -64, 120);
		EXPECT_THROW(app.initialize(), std::runtime_error);
		EXPECT_FALSE(app.isInitialized());

		app.beginFrame();
		app.present();
		app.endFrame();
		EXPECT_TRUE(TimingRecordFailed(app.lastFrameTiming()));
	}

	// Pre-init submit/present discards queued command and debug text.
	{
		TestD3D12App app(hInstance, 160, 120);
		ScopeExit stopCleanup([&app]() { app.stopRendering(); });
		EXPECT_FALSE(app.isInitialized());

		const size_t idA = CreateManagedSolidImage(16, 16, 0, 255, 0, 255);
		Framework::ObserverPtr<Resource::Image> imgA = Resource::ImageManager::get(idA);

		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ imgA, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
		app.drawDebugText(0, 0, L"stale");
		app.present();
		app.endFrame();
		const Rendering::FrameTimingRecord preInitRec = app.lastFrameTiming();
		EXPECT_TRUE(TimingRecordFailed(preInitRec));
		EXPECT_EQ(1ULL, preInitRec.frameIndex);

		Resource::ImageManager::release(idA);

		app.initialize();
		ASSERT_TRUE(app.isInitialized());

		ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
		app.beginFrame();
		app.present();
		app.endFrame();
		EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming(), &preInitRec.presentCallEndTime));

		Rendering::ReadbackImage readback;
		ASSERT_TRUE(app.takeLastReadback(readback));
		ASSERT_EQ(160U, readback.width);
		ASSERT_EQ(120U, readback.height);
		const PixelRgba black{ 0, 0, 0, 255 };
		EXPECT_TRUE(PixelsEqual(black, ReadPixel(readback, 12, 12)));
		EXPECT_TRUE(PixelsEqual(black, ReadPixel(readback, 80, 60)));
		EXPECT_FALSE(HasWhitePixelInRect(readback, 0, 0, 64, 16));
		EXPECT_TRUE(IsDebugLayerClean(app));
	}
}

TEST(D3D12Lifecycle, ClearVSyncResizeAndExit)
{
	const PixelRgba black{ 0, 0, 0, 255 };
	TestD3D12App app(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	app.initialize();
	ASSERT_TRUE(app.isInitialized());

	// Initial empty frame clear at 160x120.
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.present();
	app.endFrame();
	const Rendering::FrameTimingRecord rec1 = app.lastFrameTiming();
	EXPECT_TRUE(TimingRecordSucceeded(rec1));
	Rendering::ReadbackImage rb1;
	ASSERT_TRUE(app.takeLastReadback(rb1));
	ASSERT_EQ(160U, rb1.width);
	ASSERT_EQ(120U, rb1.height);
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb1, 0, 0)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb1, 159, 0)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb1, 0, 119)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb1, 159, 119)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb1, 80, 60)));

	// Resize to 240x160.
	app.triggerResize(240, 160, SIZE_RESTORED);
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.present();
	app.endFrame();
	const Rendering::FrameTimingRecord rec2 = app.lastFrameTiming();
	EXPECT_TRUE(TimingRecordSucceeded(rec2, &rec1.presentCallEndTime));
	Rendering::ReadbackImage rb2;
	ASSERT_TRUE(app.takeLastReadback(rb2));
	ASSERT_EQ(240U, rb2.width);
	ASSERT_EQ(160U, rb2.height);
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb2, 239, 159)));

	// Minimized 0x0 WM_SIZE keeps app initialized.
	app.triggerResize(0, 0, SIZE_MINIMIZED);
	EXPECT_TRUE(app.isInitialized());
	app.beginFrame();
	app.present();
	app.endFrame();
	const Rendering::FrameTimingRecord minRec = app.lastFrameTiming();
	EXPECT_EQ(rec2.frameIndex + 1, minRec.frameIndex);
	EXPECT_LE(rec2.presentCallEndTime, minRec.frameStartTime);
	EXPECT_LE(minRec.frameStartTime, minRec.presentCallStartTime);
	EXPECT_LE(minRec.presentCallStartTime, minRec.presentCallEndTime);
	EXPECT_TRUE(IsDebugLayerClean(app));

	// Restore to 192x128.
	app.triggerResize(192, 128, SIZE_RESTORED);
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.present();
	app.endFrame();
	const Rendering::FrameTimingRecord restoreRec = app.lastFrameTiming();
	EXPECT_TRUE(TimingRecordSucceeded(restoreRec, &minRec.presentCallEndTime));
	Rendering::ReadbackImage rb3;
	ASSERT_TRUE(app.takeLastReadback(rb3));
	ASSERT_EQ(192U, rb3.width);
	ASSERT_EQ(128U, rb3.height);
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb3, 191, 127)));

	// Move and resize back to 160x120.
	app.triggerMove(32, 48);
	app.triggerResize(160, 120, SIZE_RESTORED);
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming(), &restoreRec.presentCallEndTime));
	Rendering::ReadbackImage rb4;
	ASSERT_TRUE(app.takeLastReadback(rb4));
	ASSERT_EQ(160U, rb4.width);
	ASSERT_EQ(120U, rb4.height);
	EXPECT_TRUE(IsDebugLayerClean(app));

	// stopRendering() leaves uninitialized state and subsequent present() fails cleanly.
	app.stopRendering();
	EXPECT_FALSE(app.isInitialized());
	app.beginFrame();
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordFailed(app.lastFrameTiming()));
}

TEST(D3D12Lifecycle, FenceStressAndDebugLayer)
{
	ScopedImageManager imageManager;
	TestD3D12App app(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	app.initialize();
	const size_t imgId = CreateManagedSolidImage(16, 16, 200, 100, 50, 255);
	Framework::ObserverPtr<Resource::Image> img = Resource::ImageManager::get(imgId);

	const __int32 sizes[4][2] = {
		{ 160, 120 },
		{ 200, 140 },
		{ 128, 96 },
		{ 180, 130 }
	};

	Rendering::FrameTimingRecord prevRec{};
	bool hasPrev = false;
	for (__int32 frame = 0; frame < 20; ++frame)
	{
		if (0 == (frame % 5))
		{
			const __int32 stage = frame / 5;
			app.triggerResize(sizes[stage][0], sizes[stage][1], SIZE_RESTORED);
		}
		if (19 == frame)
		{
			ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
		}
		app.beginFrame();
		app.submit(Rendering::RenderCommand2D{ img, RECT{ 12, 12, 28, 28 }, Rendering::ScaleMode::Fixed });
		app.present();
		app.endFrame();

		const Rendering::FrameTimingRecord rec = app.lastFrameTiming();
		EXPECT_TRUE(TimingRecordSucceeded(rec, hasPrev ? &prevRec.presentCallEndTime : nullptr));
		if (hasPrev)
		{
			EXPECT_LT(prevRec.frameIndex, rec.frameIndex);
		}
		prevRec = rec;
		hasPrev = true;
	}

	Rendering::ReadbackImage readback;
	ASSERT_TRUE(app.takeLastReadback(readback));
	ASSERT_EQ(180U, readback.width);
	ASSERT_EQ(130U, readback.height);
	const PixelRgba expected{ 200, 100, 50, 255 };
	EXPECT_TRUE(PixelsEqual(expected, ReadPixel(readback, 20, 20)));
	EXPECT_TRUE(IsDebugLayerClean(app));
}
