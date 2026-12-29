//--------------------------------------------------------------------------------------
// File: BackendFrameTimingTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Isatronia/Rendering/D3D12Backend.h"
#include "Isatronia/Rendering/DDBackend.h"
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

	Isatronia::Rendering::IRenderingContext& context = app.renderingContext();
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

namespace
{
	class ObservedDDBackend final : public Isatronia::Rendering::DDBackend
	{
	public:
		void initialize(void* _WINDOW, unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT) override
		{
			DDBackend::initialize(mRejectWindow ? nullptr : _WINDOW, _WIDTH, _HEIGHT);
		}

		std::optional<Isatronia::Rendering::BackendFrameResult> present(const Isatronia::Rendering::RenderBatch& _BATCH) override
		{
			++mBatches;
			mCommands = _BATCH.commands.size();
			mOverlays = _BATCH.debugTexts.size();
			mCaptureRequested = _BATCH.captureReadback;
			return DDBackend::present(_BATCH);
		}

	protected:
		HRESULT lockSurface(DDSURFACEDESC2& _DESC) override
		{
			++mLocks;
			if (FAILED(mLockError))
			{
				return mLockError;
			}
			const HRESULT hr = DDBackend::lockSurface(_DESC);
			if (mHidePixels)
			{
				_DESC.lpSurface = nullptr;
			}
			return hr;
		}

		HRESULT unlockSurface() noexcept override
		{
			++mUnlocks;
			const HRESULT hr = DDBackend::unlockSurface();
			return FAILED(hr) ? hr : mUnlockError;
		}

		std::optional<ReadbackImage> captureReadback() const override
		{
			++mCaptures;
			if (mFailCapture)
			{
				throw std::bad_alloc();
			}
			return DDBackend::captureReadback();
		}

		HRESULT presentSurface(IDirectDrawSurface7& _TARGET, RECT _DEST, IDirectDrawSurface7& _SOURCE, RECT _SRC) override
		{
			++mPresents;
			return FAILED(mPresentError) ? mPresentError : DDBackend::presentSurface(_TARGET, _DEST, _SOURCE, _SRC);
		}

	public:
		bool mRejectWindow = false;
		bool mHidePixels = false;
		HRESULT mLockError = S_OK;
		HRESULT mUnlockError = S_OK;
		HRESULT mPresentError = S_OK;
		unsigned __int32 mLocks = 0;
		unsigned __int32 mUnlocks = 0;
		unsigned __int32 mPresents = 0;
		unsigned __int32 mBatches = 0;
		size_t mCommands = 0;
		size_t mOverlays = 0;
		bool mCaptureRequested = false;
		bool mFailCapture = false;
		mutable unsigned __int32 mCaptures = 0;
	};
}

TEST(BackendFrameTiming, DDrawPhasesAndDiscard)
{
	ScopedImageManager imageManager;
	auto backend = std::make_unique<ObservedDDBackend>();
	ObservedDDBackend& device = *backend;
	TestDDApp app(GetModuleHandleW(nullptr), std::move(backend));

	Isatronia::Rendering::IRenderingContext& context = app.renderingContext();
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
	EXPECT_EQ(0U, device.mBatches);
	EXPECT_LE(failRec.frameStartTime, failRec.presentCallStartTime);
	EXPECT_LE(failRec.presentCallStartTime, failRec.presentCallEndTime);
	ImageManager::release(preInitId);

	app.initialize();
	EXPECT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	EXPECT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());

	// frame1
	app.beginFrame();
	app.present();
	const FrameTimingRecord deferred = context.lastFrameTiming();
	ReadbackImage first;
	EXPECT_FALSE(context.takeLastReadback(first));
	app.endFrame();
	EXPECT_EQ(failRec.frameIndex, deferred.frameIndex);
	EXPECT_EQ(1U, device.mBatches);
	EXPECT_EQ(0U, device.mCommands);
	EXPECT_EQ(0U, device.mOverlays);
	EXPECT_TRUE(device.mCaptureRequested);
	EXPECT_EQ(1U, device.mCaptures);
	const FrameTimingRecord rec1 = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, rec1.status);
	EXPECT_EQ(0, rec1.errorCode);
	EXPECT_EQ(failRec.frameIndex + 1, rec1.frameIndex);
	EXPECT_LE(failRec.presentCallEndTime, rec1.frameStartTime);
	EXPECT_LE(rec1.frameStartTime, rec1.presentCallStartTime);
	EXPECT_LE(rec1.presentCallStartTime, rec1.presentCallEndTime);

	ASSERT_TRUE(context.takeLastReadback(first));
	EXPECT_EQ(rec1.frameIndex, first.frameIndex);
	EXPECT_TRUE(ReadbackRectAllBlack(first, 0, 0, 96, 48));
	ReadbackImage untouched{ 1, 1, { 1, 2, 3, 4 }, 42 };
	EXPECT_FALSE(context.takeLastReadback(untouched));
	EXPECT_EQ(42ULL, untouched.frameIndex);
	EXPECT_EQ(1U, untouched.width);
	EXPECT_EQ(1U, untouched.height);
	EXPECT_EQ((std::vector<unsigned __int8>{ 1, 2, 3, 4 }), untouched.rgbaPixels);

	// frame2
	app.beginFrame();
	app.drawDebugText(0, 0, L"one frame");
	app.present();
	app.endFrame();
	EXPECT_EQ(1U, device.mOverlays);
	EXPECT_FALSE(device.mCaptureRequested);
	EXPECT_EQ(1U, device.mCaptures);
	EXPECT_FALSE(context.takeLastReadback(untouched));
	const FrameTimingRecord rec2 = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, rec2.status);
	EXPECT_EQ(0, rec2.errorCode);
	EXPECT_EQ(rec1.frameIndex + 1, rec2.frameIndex);
	EXPECT_LE(rec1.presentCallEndTime, rec2.frameStartTime);
	EXPECT_LE(rec2.frameStartTime, rec2.presentCallStartTime);
	EXPECT_LE(rec2.presentCallStartTime, rec2.presentCallEndTime);

	// Stop must also discard a live command and text that have never reached present.
	const size_t queuedId = CreateManagedRedImage(77, 4, 4);
	app.submit(RenderCommand2D{ ImageManager::get(queuedId), RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.drawDebugText(0, 0, L"before stop");

	// stopped_fail regression (no double increment).
	app.stopRendering();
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
	const size_t idB = CreateManagedRedImage(255, 4, 4);
	ASSERT_NE(idA, idB);
	ObserverPtr<Image> imageA = ImageManager::get(idA);
	ObserverPtr<Image> imageB = ImageManager::get(idB);
	ASSERT_TRUE(imageA.isValid() && imageB.isValid());

	app.stopRendering();
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	app.beginFrame();
	app.submit(RenderCommand2D{ imageA, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.drawDebugText(0, 0, L"stale-a");
	app.present();
	app.endFrame();
	const FrameTimingRecord discardRec = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Failed, discardRec.status);
	EXPECT_EQ(2U, device.mBatches);
	EXPECT_EQ(stopRec.frameIndex + 1, discardRec.frameIndex);
	ImageManager::release(idA);

	// recover_b
	app.reinitializeForTest();
	EXPECT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	app.beginFrame();
	app.submit(RenderCommand2D{ imageB, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.present();
	app.endFrame();
	const FrameTimingRecord recoverRec = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, recoverRec.status);
	EXPECT_EQ(3U, device.mBatches);
	EXPECT_EQ(1U, device.mCommands);
	EXPECT_EQ(0U, device.mOverlays);
	EXPECT_EQ(discardRec.frameIndex + 1, recoverRec.frameIndex);
	ASSERT_TRUE(context.takeLastReadback(first));
	EXPECT_EQ(recoverRec.frameIndex, first.frameIndex);
	EXPECT_TRUE(ReadbackPixelEquals(first, 0, 0, 255, 0, 0, 255));
	EXPECT_TRUE(ReadbackPixelEquals(first, 4, 4, 0, 0, 0, 255));

	ImageManager::release(queuedId);

	// null_guard
	const ObserverPtr<Image> nullObserver = ObserverPtr<Image>(std::shared_ptr<Image>());
	app.beginFrame();
	app.submit(RenderCommand2D{ nullObserver, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
	app.present();
	app.endFrame();
	const FrameTimingRecord nullGuardRec = app.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Succeeded, nullGuardRec.status);
	EXPECT_EQ(4U, device.mBatches);
	EXPECT_EQ(0U, device.mCommands);
	EXPECT_EQ(0U, device.mOverlays);
	EXPECT_EQ(recoverRec.frameIndex + 1, nullGuardRec.frameIndex);
	EXPECT_FALSE(device.mCaptureRequested);
	EXPECT_FALSE(context.takeLastReadback(untouched));
	EXPECT_EQ(42ULL, untouched.frameIndex);
	EXPECT_EQ((std::vector<unsigned __int8>{ 1, 2, 3, 4 }), untouched.rgbaPixels);
}

TEST(BackendFrameTiming, DDrawLockUnlockAndPresentFailures)
{
	auto backend = std::make_unique<ObservedDDBackend>();
	ObservedDDBackend& device = *backend;
	TestDDApp app(GetModuleHandleW(nullptr), std::move(backend));
	Isatronia::Rendering::IRenderingContext& context = app.renderingContext();
	device.mRejectWindow = true;
	try
	{
		app.initialize();
		FAIL() << "Missing DirectDraw initialization failure";
	}
	catch (const std::runtime_error& error)
	{
		EXPECT_NE(std::string::npos, std::string(error.what()).find("DirectDraw"));
	}
	EXPECT_EQ(Isatronia::Rendering::BackendType::DDraw, context.backendType());
	EXPECT_THROW(app.run(), std::logic_error);
	EXPECT_EQ(nullptr, app.getMainWnd());
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	device.mRejectWindow = false;
	app.initialize();

	auto failFrame = [&](HRESULT error, bool immediate)
	{
		ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		const FrameTimingRecord previous = context.lastFrameTiming();
		context.beginFrame();
		const Isatronia::Framework::TimePoint afterLock = Isatronia::Framework::Clock::now();
		context.drawDebugText(0, 0, L"discard");
		context.present();
		const FrameTimingRecord beforeEnd = context.lastFrameTiming();
		context.endFrame();
		const FrameTimingRecord record = context.lastFrameTiming();
		ReadbackImage discarded;
		EXPECT_FALSE(context.takeLastReadback(discarded));
		EXPECT_EQ(previous.frameIndex + (immediate ? 1 : 0), beforeEnd.frameIndex);
		if (immediate)
		{
			if (FAILED(device.mLockError))
			{
				EXPECT_LE(beforeEnd.presentCallEndTime, afterLock);
			}
			EXPECT_EQ(error, beforeEnd.errorCode);
			EXPECT_EQ(beforeEnd.presentCallEndTime, record.presentCallEndTime);
		}
		EXPECT_EQ(previous.frameIndex + 1, record.frameIndex);
		EXPECT_EQ(FramePresentStatus::Failed, record.status);
		EXPECT_EQ(error, record.errorCode);
		if (immediate || FAILED(device.mUnlockError))
		{
			EXPECT_EQ(record.presentCallStartTime, record.presentCallEndTime);
		}
		EXPECT_LE(record.frameStartTime, record.presentCallStartTime);
		EXPECT_LE(record.presentCallStartTime, record.presentCallEndTime);
	};

	device.mLockError = DDERR_SURFACEBUSY;
	failFrame(DDERR_SURFACEBUSY, true);
	EXPECT_EQ(1U, device.mLocks);
	EXPECT_EQ(0U, device.mUnlocks);
	EXPECT_EQ(0U, device.mPresents);
	EXPECT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());

	// A held lock still needs releasing. A later Unlock error cannot replace the earlier failure.
	device.mLockError = S_OK;
	device.mHidePixels = true;
	device.mUnlockError = DDERR_NOTLOCKED;
	failFrame(E_FAIL, true);
	EXPECT_EQ(1U, device.mUnlocks);
	EXPECT_EQ(0U, device.mPresents);

	device.mHidePixels = false;
	failFrame(DDERR_NOTLOCKED, false);
	EXPECT_EQ(2U, device.mUnlocks);
	EXPECT_EQ(0U, device.mPresents);

	device.mUnlockError = S_OK;
	device.mPresentError = DDERR_WASSTILLDRAWING;
	failFrame(DDERR_WASSTILLDRAWING, false);
	EXPECT_EQ(3U, device.mUnlocks);
	EXPECT_EQ(1U, device.mPresents);

	device.mPresentError = S_OK;
	device.mLockError = DDERR_SURFACELOST;
	failFrame(DDERR_SURFACELOST, true);
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	EXPECT_EQ(3U, device.mUnlocks);
	EXPECT_EQ(1U, device.mPresents);
	EXPECT_EQ(0U, device.mOverlays);
	device.mLockError = S_OK;
	app.reinitializeForTest();
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	context.beginFrame();
	context.present();
	context.endFrame();
	EXPECT_EQ(FramePresentStatus::Succeeded, context.lastFrameTiming().status);
	EXPECT_EQ(6ULL, context.lastFrameTiming().frameIndex);
	EXPECT_EQ(4U, device.mUnlocks);
	EXPECT_EQ(2U, device.mPresents);
	EXPECT_EQ(0U, device.mOverlays);
	EXPECT_TRUE(device.mCaptureRequested);
	EXPECT_EQ(3U, device.mCaptures);

	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	context.beginFrame();
	context.present();
	ReadbackImage discarded;
	EXPECT_FALSE(context.takeLastReadback(discarded));
	app.stopRendering();
	app.stopRendering();
	context.endFrame();
	EXPECT_EQ(5U, device.mUnlocks);
	EXPECT_EQ(2U, device.mPresents);
	EXPECT_EQ(7ULL, context.lastFrameTiming().frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, context.lastFrameTiming().status);
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	EXPECT_FALSE(context.takeLastReadback(discarded));
}

TEST(BackendFrameTiming, DDrawCaptureFailureDoesNotRetryOrFailPresentation)
{
	auto backend = std::make_unique<ObservedDDBackend>();
	ObservedDDBackend& device = *backend;
	TestDDApp app(GetModuleHandleW(nullptr), std::move(backend));
	app.initialize();
	auto frame = [&app]()
	{
		app.beginFrame();
		app.present();
		app.endFrame();
		EXPECT_EQ(FramePresentStatus::Succeeded, app.lastFrameTiming().status);
	};

	ASSERT_EQ(ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	frame();
	// Leave the first capture unread. A new attempt must invalidate it even if allocation fails.
	device.mFailCapture = true;
	ASSERT_EQ(ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	frame();
	ReadbackImage image;
	EXPECT_FALSE(app.takeLastReadback(image));
	device.mFailCapture = false;
	frame();
	EXPECT_FALSE(app.takeLastReadback(image));
	EXPECT_EQ(2U, device.mCaptures);
	EXPECT_EQ(3U, device.mPresents);
	ASSERT_EQ(ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	frame();
	ASSERT_TRUE(app.takeLastReadback(image));
	EXPECT_EQ(4ULL, image.frameIndex);
	app.stopRendering();
}

TEST(BackendFrameTiming, DDrawResizesWithTheApplicationWindow)
{
	TestDDApp app(GetModuleHandleW(nullptr));
	app.initialize();
	ASSERT_TRUE(SetWindowPos(app.getMainWnd(), nullptr, 85, 60, 310, 190, SWP_NOACTIVATE | SWP_NOZORDER));
	RECT client{};
	ASSERT_TRUE(GetClientRect(app.getMainWnd(), &client));
	ASSERT_GT(client.right, 0);
	ASSERT_GT(client.bottom, 0);
	ScopedImageManager images;
	const size_t id = CreateManagedRedImage(255, 4, 4);
	const LONG x = client.right - 1;
	const LONG y = client.bottom - 1;
	ASSERT_EQ(ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit({ ImageManager::get(id), { x, y, 0, 0 } });
	app.present();
	app.endFrame();
	ASSERT_EQ(FramePresentStatus::Succeeded, app.lastFrameTiming().status);
	ReadbackImage image;
	ASSERT_TRUE(app.takeLastReadback(image));
	EXPECT_EQ(static_cast<DWORD>(client.right), image.width);
	EXPECT_EQ(static_cast<DWORD>(client.bottom), image.height);
	EXPECT_TRUE(ReadbackPixelEquals(image, x, y, 255, 0, 0, 255));
	HDC dc = GetDC(app.getMainWnd());
	ASSERT_NE(nullptr, dc);
	ScopeExit release([&]() { ReleaseDC(app.getMainWnd(), dc); });
	EXPECT_EQ(RGB(255, 0, 0), GetPixel(dc, x, y));
}

namespace
{
	struct BackendCase
	{
		Isatronia::Rendering::BackendType type;
		ReadbackRequestResult request;
		const char* name;
	};

	template<class Backend>
	class ObservedResumeBackend final : public Backend
	{
	public:
		explicit ObservedResumeBackend(unsigned __int32& _CALLS) : _mCalls(_CALLS) {}

		std::optional<Isatronia::Rendering::BackendFrameResult> present(const Isatronia::Rendering::RenderBatch& _BATCH) override
		{
			++_mCalls;
			EXPECT_TRUE(_BATCH.commands.empty());
			EXPECT_TRUE(_BATCH.debugTexts.empty());
			EXPECT_EQ(2U == _mCalls && this->supportsReadback(), _BATCH.captureReadback);
			return Backend::present(_BATCH);
		}

	private:
		unsigned __int32& _mCalls;
	};

	class BackendFrameContract : public testing::TestWithParam<BackendCase>
	{
	};
}

TEST_P(BackendFrameContract, StopBeforePresentAndResume)
{
	namespace Rendering = Isatronia::Rendering;
	const BackendCase& instance = GetParam();
	unsigned __int32 submissions = 0;
	std::unique_ptr<Rendering::IRenderBackend> backend;
	if (Rendering::BackendType::D3D12 == instance.type)
	{
		backend = std::make_unique<ObservedResumeBackend<Rendering::D3D12Backend>>(submissions);
	}
	else
	{
		backend = std::make_unique<ObservedResumeBackend<Rendering::DDBackend>>(submissions);
	}

	ScopedImageManager images;
	Isatronia::TestSupport::TestApp app(GetModuleHandleW(nullptr), std::move(backend));
	Rendering::IRenderingContext& context = app.renderingContext();
	ASSERT_EQ(instance.type, context.backendType());
	app.initialize();
	ASSERT_EQ(app.getMainWnd(), context.nativeWindowHandle());
	const size_t id = CreateManagedRedImage(255, 4, 4);
	ASSERT_EQ(instance.request, context.requestNextFrameReadback());
	context.beginFrame();
	context.submit(RenderCommand2D{ ImageManager::get(id), RECT{ 8, 8, 12, 12 }, ScaleMode::Fixed });
	context.drawDebugText(16, 16, L"discard");
	app.stopRendering();
	context.endFrame();
	EXPECT_EQ(nullptr, context.nativeWindowHandle());
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	EXPECT_EQ(FramePresentStatus::NotPresented, context.lastFrameTiming().status);
	EXPECT_EQ(0ULL, context.lastFrameTiming().frameIndex);

	app.reinitializeForTest();
	ASSERT_EQ(app.getMainWnd(), context.nativeWindowHandle());
	context.beginFrame();
	context.present();
	context.endFrame();
	EXPECT_EQ(1U, submissions);
	const FrameTimingRecord first = context.lastFrameTiming();
	ASSERT_TRUE(Isatronia::TestSupport::TimingRecordSucceeded(first));
	EXPECT_EQ(1ULL, first.frameIndex);
	ReadbackImage image;
	EXPECT_FALSE(context.takeLastReadback(image));

	ASSERT_EQ(instance.request, context.requestNextFrameReadback());
	context.beginFrame();
	context.present();
	context.endFrame();
	EXPECT_EQ(2U, submissions);
	const FrameTimingRecord second = context.lastFrameTiming();
	ASSERT_TRUE(Isatronia::TestSupport::TimingRecordSucceeded(second, &first.presentCallEndTime));
	EXPECT_EQ(2ULL, second.frameIndex);
	if (ReadbackRequestResult::Accepted == instance.request)
	{
		ASSERT_TRUE(context.takeLastReadback(image));
		EXPECT_EQ(second.frameIndex, image.frameIndex);
		EXPECT_TRUE(ReadbackRectAllBlack(image, 0, 0, 96, 48));
	}
	EXPECT_FALSE(context.takeLastReadback(image));
	ImageManager::release(id);
}

INSTANTIATE_TEST_SUITE_P(
	,
	BackendFrameContract,
	testing::Values(
		BackendCase{ Isatronia::Rendering::BackendType::D3D12, ReadbackRequestResult::Accepted, "D3D12" },
		BackendCase{ Isatronia::Rendering::BackendType::DDraw, ReadbackRequestResult::Accepted, "DDraw" }),
	[](const testing::TestParamInfo<BackendCase>& _CASE) { return std::string(_CASE.param.name); });
