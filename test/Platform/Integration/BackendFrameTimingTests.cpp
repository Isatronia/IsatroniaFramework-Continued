//--------------------------------------------------------------------------------------
// File: BackendFrameTimingTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <memory>
#include <vector>

#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/SyntheticImageBuilder.h"
#include "Support/TestApps.h"

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::FramePresentStatus;
	using Isatronia::Rendering::FrameTimingRecord;
	using Isatronia::Rendering::ReadbackImage;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderCommand2D;
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageManager;
	using Isatronia::TestSupport::CreateManagedRedImage;
	using Isatronia::TestSupport::CreateManagedSolidImage;
	using Isatronia::TestSupport::IsDebugLayerClean;
	using Isatronia::TestSupport::ReadbackPixelEquals;
	using Isatronia::TestSupport::ReadbackRectAllBlack;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::ScopedImageManager;
	using Isatronia::TestSupport::TestD3D12App;
	using Isatronia::TestSupport::TestDDApp;
} // namespace

TEST(BackendFrameTiming, D3D12PhasesAndReadback)
{
	ScopedImageManager imageManager;
	TestD3D12App app(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	Isatronia::Rendering::IRenderingContext& context = app;
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	const FrameTimingRecord initRec = app.lastFrameTiming();
	EXPECT_EQ(0ULL, initRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::NotPresented, initRec.status);
	EXPECT_EQ(0, initRec.errorCode);

	// Phase 1: pre-init failure discards queued command and debug text.
	const size_t preInitId = CreateManagedSolidImage(16, 16, 0, 255, 0, 255);
	ObserverPtr<Image> preInitImage = ImageManager::get(preInitId);
	ASSERT_TRUE(preInitImage.isValid());

	app.beginFrame();
	app.submit(RenderCommand2D{ preInitImage, RECT{ 10, 10, 26, 26 }, ScaleMode::Fixed });
	app.drawDebugText(0, 0, L"pre-init stale");
	app.present();
	app.endFrame();
	const FrameTimingRecord failRec = app.lastFrameTiming();
	EXPECT_EQ(1ULL, failRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, failRec.status);
	EXPECT_NE(0, failRec.errorCode);
	EXPECT_LE(failRec.frameStartTime, failRec.presentCallStartTime);
	EXPECT_LE(failRec.presentCallStartTime, failRec.presentCallEndTime);
	ImageManager::release(preInitId);

	app.initialize();
	ASSERT_TRUE(app.isInitialized());

	// Repeated requests coalesce into the same capture, with no pre-init items.
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	app.beginFrame();
	app.present();
	app.endFrame();
	const FrameTimingRecord rec1 = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, rec1.status);
	EXPECT_EQ(0, rec1.errorCode);
	EXPECT_EQ(2ULL, rec1.frameIndex);
	EXPECT_LE(failRec.presentCallEndTime, rec1.frameStartTime);
	EXPECT_LE(rec1.frameStartTime, rec1.presentCallStartTime);
	EXPECT_LE(rec1.presentCallStartTime, rec1.presentCallEndTime);

	ReadbackImage rbFrame1;
	ASSERT_TRUE(context.takeLastReadback(rbFrame1));
	EXPECT_EQ(rec1.frameIndex, rbFrame1.frameIndex);
	EXPECT_FALSE(context.takeLastReadback(rbFrame1));
	EXPECT_EQ(rec1.frameIndex, rbFrame1.frameIndex);
	ASSERT_EQ(160U, rbFrame1.width);
	ASSERT_EQ(120U, rbFrame1.height);
	EXPECT_TRUE(ReadbackPixelEquals(rbFrame1, 12, 12, 0, 0, 0, 255));
	EXPECT_TRUE(ReadbackRectAllBlack(rbFrame1, 0, 0, 64, 16));

	// Phase 3: frame2.
	app.beginFrame();
	app.present();
	app.endFrame();
	const FrameTimingRecord rec2 = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, rec2.status);
	EXPECT_EQ(0, rec2.errorCode);
	EXPECT_EQ(3ULL, rec2.frameIndex);
	EXPECT_LE(rec1.presentCallEndTime, rec2.frameStartTime);
	EXPECT_LE(rec2.frameStartTime, rec2.presentCallStartTime);
	EXPECT_LE(rec2.presentCallStartTime, rec2.presentCallEndTime);
	EXPECT_TRUE(IsDebugLayerClean(app));

	// Phase 4: stopped_fail via public stopRendering().
	app.stopRendering();
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	app.beginFrame();
	app.present();
	app.endFrame();
	const FrameTimingRecord stopRec = app.lastFrameTiming();
	EXPECT_EQ(4ULL, stopRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, stopRec.status);
	EXPECT_NE(0, stopRec.errorCode);
	EXPECT_LE(rec2.presentCallEndTime, stopRec.frameStartTime);
	EXPECT_LE(stopRec.frameStartTime, stopRec.presentCallStartTime);
	EXPECT_LE(stopRec.presentCallStartTime, stopRec.presentCallEndTime);

	// Phase 5: discard_a_fail while stopped.
	const size_t idA = CreateManagedSolidImage(16, 16, 255, 0, 0, 255);
	const size_t idB = CreateManagedSolidImage(16, 16, 0, 0, 255, 255);
	ASSERT_NE(idA, idB);
	ObserverPtr<Image> imageA = ImageManager::get(idA);
	ObserverPtr<Image> imageB = ImageManager::get(idB);
	ASSERT_TRUE(imageA.isValid() && imageB.isValid());

	app.beginFrame();
	app.submit(RenderCommand2D{ imageA, RECT{ 10, 10, 26, 26 }, ScaleMode::Fixed });
	app.drawDebugText(0, 0, L"stale-a");
	app.present();
	app.endFrame();
	const FrameTimingRecord discardRec = app.lastFrameTiming();
	EXPECT_EQ(5ULL, discardRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, discardRec.status);
	EXPECT_NE(0, discardRec.errorCode);
	EXPECT_LE(stopRec.presentCallEndTime, discardRec.frameStartTime);
	EXPECT_LE(discardRec.frameStartTime, discardRec.presentCallStartTime);
	EXPECT_LE(discardRec.presentCallStartTime, discardRec.presentCallEndTime);
	ImageManager::release(idA);

	// Phase 6: recover_b after reinitializeForTest().
	app.reinitializeForTest();
	ASSERT_TRUE(app.isInitialized());

	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	app.beginFrame();
	app.submit(RenderCommand2D{ imageB, RECT{ 40, 40, 56, 56 }, ScaleMode::Fixed });
	app.present();
	app.endFrame();
	const FrameTimingRecord recoverRec = app.lastFrameTiming();
	EXPECT_EQ(6ULL, recoverRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::Succeeded, recoverRec.status);
	EXPECT_EQ(0, recoverRec.errorCode);
	EXPECT_LE(discardRec.presentCallEndTime, recoverRec.frameStartTime);
	EXPECT_LE(recoverRec.frameStartTime, recoverRec.presentCallStartTime);
	EXPECT_LE(recoverRec.presentCallStartTime, recoverRec.presentCallEndTime);

	ReadbackImage rbRecover;
	ASSERT_TRUE(context.takeLastReadback(rbRecover));
	EXPECT_EQ(recoverRec.frameIndex, rbRecover.frameIndex);
	ASSERT_EQ(160U, rbRecover.width);
	ASSERT_EQ(120U, rbRecover.height);
	EXPECT_TRUE(ReadbackPixelEquals(rbRecover, 12, 12, 0, 0, 0, 255));
	EXPECT_TRUE(ReadbackRectAllBlack(rbRecover, 0, 0, 64, 16));
	EXPECT_TRUE(ReadbackPixelEquals(rbRecover, 42, 42, 0, 0, 255, 255));

	// Phase 7: null ObserverPtr<Image> guard.
	const ObserverPtr<Image> nullObserver = ObserverPtr<Image>(std::shared_ptr<Image>());
	app.beginFrame();
	app.submit(RenderCommand2D{ nullObserver, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.present();
	app.endFrame();
	const FrameTimingRecord nullGuardRec = app.lastFrameTiming();
	EXPECT_EQ(7ULL, nullGuardRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::Succeeded, nullGuardRec.status);
	EXPECT_EQ(0, nullGuardRec.errorCode);
	EXPECT_LE(recoverRec.presentCallEndTime, nullGuardRec.frameStartTime);
	EXPECT_LE(nullGuardRec.frameStartTime, nullGuardRec.presentCallStartTime);
	EXPECT_LE(nullGuardRec.presentCallStartTime, nullGuardRec.presentCallEndTime);
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(BackendFrameTiming, DDrawPhasesAndDiscard)
{
	ScopedImageManager imageManager;
	TestDDApp app(GetModuleHandleW(nullptr));

	Isatronia::Rendering::IRenderingContext& context = app;
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	const FrameTimingRecord initRec = app.lastFrameTiming();
	EXPECT_EQ(0ULL, initRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::NotPresented, initRec.status);
	EXPECT_EQ(0, initRec.errorCode);

	// Pre-init failure discard path.
	const size_t preInitId = CreateManagedRedImage(11, 4, 4);
	ObserverPtr<Image> preInitImage = ImageManager::get(preInitId);
	ASSERT_TRUE(preInitImage.isValid());

	app.beginFrame();
	app.submit(RenderCommand2D{ preInitImage, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.drawDebugText(0, 0, L"pre-init stale");
	app.present();
	app.endFrame();
	const FrameTimingRecord failRec = app.lastFrameTiming();
	EXPECT_EQ(1ULL, failRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, failRec.status);
	EXPECT_NE(0, failRec.errorCode);
	EXPECT_EQ(0U, app.pendingCommandCountForTest());
	EXPECT_EQ(0U, app.pendingDebugTextCountForTest());
	EXPECT_LE(failRec.frameStartTime, failRec.presentCallStartTime);
	EXPECT_LE(failRec.presentCallStartTime, failRec.presentCallEndTime);
	ImageManager::release(preInitId);

	app.initialize();
	EXPECT_EQ(ReadbackRequestResult::Unsupported, context.requestNextFrameReadback());
	EXPECT_EQ(ReadbackRequestResult::Unsupported, context.requestNextFrameReadback());

	// frame1
	app.beginFrame();
	app.present();
	app.endFrame();
	const FrameTimingRecord rec1 = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, rec1.status);
	EXPECT_EQ(0, rec1.errorCode);
	EXPECT_EQ(failRec.frameIndex + 1, rec1.frameIndex);
	EXPECT_LE(failRec.presentCallEndTime, rec1.frameStartTime);
	EXPECT_LE(rec1.frameStartTime, rec1.presentCallStartTime);
	EXPECT_LE(rec1.presentCallStartTime, rec1.presentCallEndTime);

	ReadbackImage untouched{ 1, 1, { 1, 2, 3, 4 }, 42 };
	EXPECT_FALSE(context.takeLastReadback(untouched));
	EXPECT_EQ(42ULL, untouched.frameIndex);
	EXPECT_EQ(1U, untouched.width);
	EXPECT_EQ(1U, untouched.height);
	EXPECT_EQ((std::vector<unsigned __int8>{ 1, 2, 3, 4 }), untouched.rgbaPixels);

	// frame2
	app.beginFrame();
	app.present();
	app.endFrame();
	const FrameTimingRecord rec2 = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, rec2.status);
	EXPECT_EQ(0, rec2.errorCode);
	EXPECT_EQ(rec1.frameIndex + 1, rec2.frameIndex);
	EXPECT_LE(rec1.presentCallEndTime, rec2.frameStartTime);
	EXPECT_LE(rec2.frameStartTime, rec2.presentCallStartTime);
	EXPECT_LE(rec2.presentCallStartTime, rec2.presentCallEndTime);

	// stopped_fail regression (no double increment).
	app.setStopFlagForTest(true);
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	app.beginFrame();
	app.present();
	app.endFrame();
	const FrameTimingRecord stopRec = app.lastFrameTiming();
	EXPECT_EQ(rec2.frameIndex + 1, stopRec.frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, stopRec.status);
	EXPECT_NE(0, stopRec.errorCode);
	EXPECT_LE(rec2.presentCallEndTime, stopRec.frameStartTime);
	EXPECT_LE(stopRec.frameStartTime, stopRec.presentCallStartTime);
	EXPECT_LE(stopRec.presentCallStartTime, stopRec.presentCallEndTime);

	// discard_a_fail
	const size_t idA = CreateManagedRedImage(100, 4, 4);
	const size_t idB = CreateManagedRedImage(200, 4, 4);
	ASSERT_NE(idA, idB);
	ObserverPtr<Image> imageA = ImageManager::get(idA);
	ObserverPtr<Image> imageB = ImageManager::get(idB);
	ASSERT_TRUE(imageA.isValid() && imageB.isValid());

	app.setStopFlagForTest(true);
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	app.beginFrame();
	app.submit(RenderCommand2D{ imageA, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.drawDebugText(0, 0, L"stale-a");
	app.present();
	app.endFrame();
	const FrameTimingRecord discardRec = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Failed, discardRec.status);
	EXPECT_EQ(0U, app.pendingCommandCountForTest());
	EXPECT_EQ(0U, app.pendingDebugTextCountForTest());
	ImageManager::release(idA);

	// recover_b
	app.setStopFlagForTest(false);
	EXPECT_EQ(ReadbackRequestResult::Unsupported, context.requestNextFrameReadback());
	app.beginFrame();
	app.submit(RenderCommand2D{ imageB, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.present();
	app.endFrame();
	const FrameTimingRecord recoverRec = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, recoverRec.status);
	EXPECT_EQ(0U, app.pendingCommandCountForTest());
	EXPECT_EQ(0U, app.pendingDebugTextCountForTest());

	// null_guard
	const ObserverPtr<Image> nullObserver = ObserverPtr<Image>(std::shared_ptr<Image>());
	app.beginFrame();
	app.submit(RenderCommand2D{ nullObserver, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.present();
	app.endFrame();
	const FrameTimingRecord nullGuardRec = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, nullGuardRec.status);
	EXPECT_EQ(0U, app.pendingCommandCountForTest());
	EXPECT_EQ(0U, app.pendingDebugTextCountForTest());
}
