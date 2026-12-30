//--------------------------------------------------------------------------------------
// File: RenderingContextTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/TestBackend.h"
#include "Support/ImageLifetime.h"
#include "Support/SyntheticImageBuilder.h"

#include <gtest/gtest.h>

#include <array>
#include <barrier>
#include <chrono>
#include <limits>
#include <memory>
#include <new>
#include <semaphore>
#include <thread>
#include <vector>

namespace
{
	using Isatronia::Rendering::ImageInput;
	using Isatronia::Framework::TimePoint;
	using Isatronia::Rendering::BackendCapability;
	using Isatronia::Rendering::BackendType;
	using Isatronia::Rendering::Crossfade;
	using Isatronia::Rendering::CrossfadeCommand;
	using Isatronia::Rendering::RenderCommand2D;
	using Isatronia::Rendering::FramePresentStatus;
	using Isatronia::Rendering::FrameTimingRecord;
	using Isatronia::Rendering::ReadbackImage;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderBatch;
	using Isatronia::Rendering::RenderingContext;
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageInfo;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::TestSupport::TestBackend;

	void FillImage(Image& _IMAGE, __int32 _WIDTH = 1, __int32 _HEIGHT = 1)
	{
		ImageInfo info;
		info.setSize(POINT{ _WIDTH, _HEIGHT });
		_IMAGE.setImage(&info, std::vector<RGBAInfo>{ RGBAInfo(10, 20, 30, 255) });
		_IMAGE.setLoadState(true);
	}

	void ExpectNoReadback(RenderingContext& _CONTEXT)
	{
		ReadbackImage output{ 1, 1, { 2, 4, 6, 8 }, 90 };
		EXPECT_FALSE(_CONTEXT.takeLastReadback(output));
		EXPECT_EQ(90ULL, output.frameIndex);
		EXPECT_EQ(1U, output.width);
		EXPECT_EQ(1U, output.height);
		EXPECT_EQ((std::vector<unsigned __int8>{ 2, 4, 6, 8 }), output.rgbaPixels);
	}

	class RenderingContextTest : public testing::Test
	{
	protected:
		RenderingContextTest()
			: mContext(createBackend(), [this]() { return mNow; })
		{
		}

		std::unique_ptr<TestBackend> createBackend()
		{
			auto backend = std::make_unique<TestBackend>();
			mBackend = backend.get();
			return backend;
		}

		void start()
		{
			mContext.initialize(this, 8, 8);
		}

		void frame()
		{
			mContext.beginFrame();
			mContext.present();
			mContext.endFrame();
		}

	protected:
		TimePoint mNow{};
		TestBackend* mBackend = nullptr;
		RenderingContext mContext;
	};
}

TEST_F(RenderingContextTest, FiltersInvalidInputsAndPreservesOrder)
{
	start();
	EXPECT_EQ(this, mContext.nativeWindowHandle());
	EXPECT_EQ(BackendType::D3D12, mContext.backendType());
	EXPECT_FALSE(mContext.supports(BackendCapability::FrameBufferFetch));

	Image image, unloaded, zeroWidth, negativeHeight, shortPixels, overflow;
	FillImage(image);
	FillImage(zeroWidth, 0, 1);
	FillImage(negativeHeight, 1, -1);
	FillImage(shortPixels, 1, 2);
	FillImage(overflow, 65536, 65536);
	const auto valid = ImageInput::borrow(image);
	const RECT rect{ 0, 0, 8, 8 };
	const RECT empty{ 3, 4, 3, 4 };
	unsigned __int32 batches = 0;
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		++batches;
		ASSERT_EQ(3U, _BATCH.commands.size());
		EXPECT_EQ(ScaleMode::Fixed, std::get<RenderCommand2D>(_BATCH.commands[0]).scaleMode);
		EXPECT_EQ(3, std::get<RenderCommand2D>(_BATCH.commands[0]).destination.left);
		EXPECT_EQ(ScaleMode::Repeat, std::get<RenderCommand2D>(_BATCH.commands[1]).scaleMode);
		EXPECT_EQ(ScaleMode::Stretch, std::get<RenderCommand2D>(_BATCH.commands[2]).scaleMode);
		for (const auto& _CMD : _BATCH.commands)
		{
			EXPECT_EQ(&image, std::get<RenderCommand2D>(_CMD).image.get());
		}
		ASSERT_EQ(2U, _BATCH.debugTexts.size());
		EXPECT_EQ(L"first", _BATCH.debugTexts[0].text);
		EXPECT_EQ(2, _BATCH.debugTexts[0].x);
		EXPECT_EQ(L"second", _BATCH.debugTexts[1].text);
		EXPECT_EQ(9, _BATCH.debugTexts[1].y);
	};
	mContext.beginFrame();
	mContext.submit({ valid, empty, ScaleMode::Fixed });
	mContext.drawDebugText(2, 3, L"first");
	for (Image* _IMAGE : std::array<Image*, 6>{ nullptr, &unloaded, &zeroWidth, &negativeHeight, &shortPixels, &overflow })
	{
		mContext.submit({ _IMAGE ? ImageInput::borrow(*_IMAGE) : ImageInput{}, rect, ScaleMode::Fixed });
	}
	mContext.submit({ valid, empty, ScaleMode::Repeat });
	mContext.submit({ valid, rect, ScaleMode::Repeat });
	mContext.submit({ valid, { 8, 2, 9, 1 }, ScaleMode::Stretch });
	mContext.drawDebugText(8, 9, L"second");
	mContext.submit({ valid, rect, ScaleMode::Stretch });
	mContext.present();
	mContext.endFrame();
	EXPECT_EQ(1U, batches);
	EXPECT_EQ(FramePresentStatus::Succeeded, mContext.lastFrameTiming().status);
}

TEST_F(RenderingContextTest, CrossfadeCopiesValuesInOneOrderedSlot)
{
	start();
	Image first, second;
	FillImage(first);
	FillImage(second);
	Crossfade effect{ ImageInput::borrow(first), ImageInput::borrow(second), 0.25 };
	RECT destination{ 2, 3, 8, 9 };
	Isatronia::Rendering::IRenderingContext& context = mContext;
	context.submit({ effect.first, destination });
	ASSERT_TRUE(context.submit(effect, destination));
	effect.progress = 0.75;
	destination = {};
	context.submit({ effect.second, destination });

	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		ASSERT_EQ(3U, _BATCH.commands.size());
		EXPECT_EQ(&first, std::get<RenderCommand2D>(_BATCH.commands[0]).image.get());
		const CrossfadeCommand& pair = std::get<CrossfadeCommand>(_BATCH.commands[1]);
		EXPECT_EQ(&first, pair.effect.first.get());
		EXPECT_EQ(&second, pair.effect.second.get());
		EXPECT_DOUBLE_EQ(0.25, pair.effect.progress);
		EXPECT_EQ(2, pair.destination.left);
		EXPECT_EQ(3, pair.destination.top);
		EXPECT_EQ(8, pair.destination.right);
		EXPECT_EQ(9, pair.destination.bottom);
		EXPECT_EQ(&second, std::get<RenderCommand2D>(_BATCH.commands[2]).image.get());
	};
	frame();
	EXPECT_EQ(1U, mBackend->mPresentationCount);
}

TEST_F(RenderingContextTest, RejectsInvalidPairsBeforeClampingEvenAtEndpoints)
{
	start();
	Image first, wide, tall, unloaded, shortPixels;
	FillImage(first);
	FillImage(shortPixels, 2, 1);
	Isatronia::TestSupport::PopulateSolidImage(wide, 2, 1, 1, 2, 3, 255);
	Isatronia::TestSupport::PopulateSolidImage(tall, 1, 2, 3, 2, 1, 255);
	const auto valid = ImageInput::borrow(first);
	const auto horizontal = ImageInput::borrow(wide);
	const auto vertical = ImageInput::borrow(tall);

	mContext.submit({ valid, {} });
	EXPECT_FALSE(mContext.submit({ valid, horizontal, 0.0 }, {}));
	EXPECT_FALSE(mContext.submit({ vertical, valid, 1.0 }, {}));
	EXPECT_FALSE(mContext.submit({ horizontal, vertical, -1.0 }, {}));
	EXPECT_FALSE(mContext.submit({ ImageInput::borrow(shortPixels), horizontal, 2.0 }, {}));
	EXPECT_FALSE(mContext.submit({ valid, ImageInput::borrow(unloaded), 0.5 }, {}));
	EXPECT_FALSE(mContext.submit({ ImageInput(), valid, 0.5 }, {}));
	EXPECT_FALSE(mContext.submit({ valid, valid, std::numeric_limits<double>::quiet_NaN() }, {}));
	ASSERT_TRUE(mContext.submit({ horizontal, horizontal, -1.0 }, {}));
	ASSERT_TRUE(mContext.submit({ vertical, vertical, 2.0 }, {}));
	mContext.submit({ horizontal, {} });
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		ASSERT_EQ(4U, _BATCH.commands.size());
		EXPECT_EQ(&first, std::get<RenderCommand2D>(_BATCH.commands[0]).image.get());
		EXPECT_DOUBLE_EQ(0.0, std::get<CrossfadeCommand>(_BATCH.commands[1]).effect.progress);
		EXPECT_DOUBLE_EQ(1.0, std::get<CrossfadeCommand>(_BATCH.commands[2]).effect.progress);
		EXPECT_EQ(&wide, std::get<RenderCommand2D>(_BATCH.commands[3]).image.get());
	};
	frame();
	EXPECT_EQ(1U, mBackend->mPresentationCount);
}

TEST_F(RenderingContextTest, CrossfadeBorrowEndsOnConsumptionDiscardOrStop)
{
	start();
	Image first, second;
	FillImage(first);
	FillImage(second);
	const Crossfade effect{ ImageInput::borrow(first), ImageInput::borrow(second), 0.5 };
	unsigned __int32 batches = 0;
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		++batches;
		ASSERT_EQ(1U, _BATCH.commands.size());
		const Crossfade& pair = std::get<CrossfadeCommand>(_BATCH.commands.front()).effect;
		EXPECT_EQ(&first, pair.first.get());
		EXPECT_EQ(&second, pair.second.get());
	};
	mBackend->mDeferPresentation = true;
	mContext.beginFrame();
	ASSERT_TRUE(mContext.submit(effect, {}));
	mContext.present();
	EXPECT_EQ(1U, batches);
	mContext.endFrame();

	// Leave both images valid so filtering cannot hide an accidental replay.
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		++batches;
		EXPECT_TRUE(_BATCH.commands.empty());
	};
	frame();
	EXPECT_EQ(2U, batches);
	ASSERT_TRUE(mContext.submit(effect, {}));
	mBackend->mAvailable = false;
	frame();
	EXPECT_EQ(FramePresentStatus::Failed, mContext.lastFrameTiming().status);
	mBackend->mAvailable = true;
	frame();
	EXPECT_EQ(3U, batches);

	ASSERT_TRUE(mContext.submit(effect, {}));
	mContext.stop();
	EXPECT_FALSE(mContext.submit(effect, {}));
	start();
	frame();
	EXPECT_EQ(4U, batches);
}

TEST_F(RenderingContextTest, SubmissionsDuringFailedPresentationSurviveFinalization)
{
	start();
	Image image;
	FillImage(image);
	const auto valid = ImageInput::borrow(image);
	std::binary_semaphore detached(0);
	std::binary_semaphore submitted(0);
	mBackend->mDeferPresentation = true;
	mBackend->mPresentError = static_cast<__int32>(E_FAIL);
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		detached.release();
		ASSERT_TRUE(submitted.try_acquire_for(std::chrono::seconds(3)));
		ASSERT_EQ(1U, _BATCH.commands.size());
		EXPECT_EQ(ScaleMode::Fixed, std::get<RenderCommand2D>(_BATCH.commands[0]).scaleMode);
		ASSERT_EQ(1U, _BATCH.debugTexts.size());
		EXPECT_EQ(L"first", _BATCH.debugTexts[0].text);
		EXPECT_FALSE(_BATCH.captureReadback);
	};
	mContext.beginFrame();
	mContext.submit({ valid, { 0, 0, 1, 1 }, ScaleMode::Fixed });
	mContext.drawDebugText(0, 0, L"first");
	std::jthread writer([&]()
	{
		ASSERT_TRUE(detached.try_acquire_for(std::chrono::seconds(3)));
		mContext.submit({ valid, { 1, 1, 2, 2 }, ScaleMode::Stretch });
		EXPECT_TRUE(mContext.submit({ valid, valid, 0.5 }, {}));
		mContext.drawDebugText(1, 1, L"second");
		EXPECT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
		submitted.release();
	});
	mContext.present();
	writer.join();
	mContext.endFrame();
	EXPECT_EQ(FramePresentStatus::Failed, mContext.lastFrameTiming().status);
	EXPECT_EQ(0U, mBackend->mCaptureCount);

	mBackend->mPresentError = 0;
	mBackend->mOnBatch = [](const RenderBatch& _BATCH)
	{
		ASSERT_EQ(2U, _BATCH.commands.size());
		EXPECT_EQ(ScaleMode::Stretch, std::get<RenderCommand2D>(_BATCH.commands[0]).scaleMode);
		EXPECT_DOUBLE_EQ(0.5, std::get<CrossfadeCommand>(_BATCH.commands[1]).effect.progress);
		ASSERT_EQ(1U, _BATCH.debugTexts.size());
		EXPECT_EQ(L"second", _BATCH.debugTexts[0].text);
		EXPECT_TRUE(_BATCH.captureReadback);
	};
	frame();
	ReadbackImage result;
	ASSERT_TRUE(mContext.takeLastReadback(result));
	EXPECT_EQ(2ULL, result.frameIndex);
	EXPECT_EQ(1U, mBackend->mCaptureCount);
}

TEST_F(RenderingContextTest, ThrowingPresentDiscardsOnlyTheDetachedBatch)
{
	start();
	Image oldImage, nextImage;
	FillImage(oldImage);
	FillImage(nextImage);
	const RECT rect{ 0, 0, 1, 1 };
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	frame(); // Leave a result unread.
	unsigned __int32 calls = 0;
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		++calls;
		if (1U == calls)
		{
			EXPECT_TRUE(_BATCH.captureReadback);
			mContext.submit({ ImageInput::borrow(nextImage), rect, ScaleMode::Fixed });
			mContext.drawDebugText(2, 3, L"next");
			EXPECT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
			throw std::bad_alloc();
		}
		if (2U == calls)
		{
			ASSERT_EQ(1U, _BATCH.commands.size());
			EXPECT_EQ(&nextImage, std::get<RenderCommand2D>(_BATCH.commands.front()).image.get());
			ASSERT_EQ(1U, _BATCH.debugTexts.size());
			EXPECT_EQ(L"next", _BATCH.debugTexts.front().text);
			EXPECT_TRUE(_BATCH.captureReadback);
			return;
		}
		EXPECT_TRUE(_BATCH.commands.empty());
		EXPECT_TRUE(_BATCH.debugTexts.empty());
		EXPECT_FALSE(_BATCH.captureReadback);
	};

	mContext.beginFrame();
	mContext.submit({ ImageInput::borrow(oldImage), rect, ScaleMode::Fixed });
	mContext.drawDebugText(0, 0, L"discard");
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mNow += std::chrono::milliseconds(1);
	EXPECT_THROW(mContext.present(), std::bad_alloc);
	const FrameTimingRecord failure = mContext.lastFrameTiming();
	EXPECT_EQ(2ULL, failure.frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, failure.status);
	EXPECT_NE(0, failure.errorCode);
	EXPECT_EQ(mNow, failure.presentCallStartTime);
	EXPECT_EQ(mNow, failure.presentCallEndTime);
	mContext.endFrame();
	EXPECT_EQ(2ULL, mContext.lastFrameTiming().frameIndex);
	ExpectNoReadback(mContext);

	mBackend->mCallStart = mNow;
	mBackend->mCallEnd = mNow;
	frame();
	ReadbackImage output;
	ASSERT_TRUE(mContext.takeLastReadback(output));
	EXPECT_EQ(3ULL, output.frameIndex);
	frame();
	EXPECT_EQ(3U, calls);
	EXPECT_EQ(4ULL, mContext.lastFrameTiming().frameIndex);
	ExpectNoReadback(mContext);
}

TEST_F(RenderingContextTest, RequestRacingCutoffBelongsToExactlyOneBatch)
{
	start();
	mContext.beginFrame();
	std::barrier startRace(2);
	std::jthread requester([&]()
	{
		startRace.arrive_and_wait();
		EXPECT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	});
	startRace.arrive_and_wait();
	mContext.present();
	requester.join();
	mContext.endFrame();
	const bool firstCaptured = 1U == mBackend->mCaptureCount;
	frame();
	EXPECT_EQ(1U, mBackend->mCaptureCount);
	ReadbackImage image;
	ASSERT_TRUE(mContext.takeLastReadback(image));
	EXPECT_EQ(firstCaptured ? 1ULL : 2ULL, image.frameIndex);
	frame();
	EXPECT_EQ(1U, mBackend->mCaptureCount);
	ExpectNoReadback(mContext);
}

TEST_F(RenderingContextTest, ConcurrentRequestsCoalesceAndOnlyOneReaderWins)
{
	start();
	constexpr size_t count = 8;
	std::barrier synchronize(count);
	std::vector<std::jthread> threads;
	for (size_t i = 0; i < count; ++i)
	{
		threads.emplace_back([&]()
		{
			synchronize.arrive_and_wait();
			EXPECT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
		});
	}
	threads.clear();
	EXPECT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	frame();
	ASSERT_EQ(1U, mBackend->mCaptureCount);

	std::array<ReadbackImage, count> outputs{};
	std::array<bool, count> won{};
	for (size_t i = 0; i < count; ++i)
	{
		threads.emplace_back([&, i]()
		{
			synchronize.arrive_and_wait();
			won[i] = mContext.takeLastReadback(outputs[i]);
		});
	}
	threads.clear();
	size_t winners = 0;
	for (size_t i = 0; i < count; ++i)
	{
		if (won[i])
		{
			++winners;
			EXPECT_EQ(1ULL, outputs[i].frameIndex);
			EXPECT_EQ(mBackend->mImage.rgbaPixels, outputs[i].rgbaPixels);
		}
		else
		{
			EXPECT_EQ(0ULL, outputs[i].frameIndex);
			EXPECT_TRUE(outputs[i].rgbaPixels.empty());
		}
	}
	EXPECT_EQ(1U, winners);
	ExpectNoReadback(mContext);
	frame();
	EXPECT_EQ(1U, mBackend->mCaptureCount);
}

TEST_F(RenderingContextTest, ReadbackRequiresBothSuccessesAndNeverRetries)
{
	start();
	unsigned __int32 attempts = 0;
	for (bool _DEFER : { false, true })
	{
		mBackend->mDeferPresentation = _DEFER;
		for (bool _CAPTURE : { false, true })
		{
			for (bool _PRESENT : { false, true })
			{
				SCOPED_TRACE(testing::Message() << "defer=" << _DEFER << " capture=" << _CAPTURE << " present=" << _PRESENT);
				mBackend->mCaptureSucceeds = _CAPTURE;
				mBackend->mPresentError = _PRESENT ? 0 : static_cast<__int32>(E_FAIL);
				ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
				mContext.beginFrame();
				mContext.present();
				++attempts;
				if (_DEFER)
				{
					ExpectNoReadback(mContext);
				}
				mContext.endFrame();
				const FrameTimingRecord record = mContext.lastFrameTiming();
				EXPECT_EQ(_PRESENT ? FramePresentStatus::Succeeded : FramePresentStatus::Failed, record.status);
				EXPECT_EQ(mBackend->mPresentError, record.errorCode);
				if (_CAPTURE && _PRESENT)
				{
					ReadbackImage image;
					ASSERT_TRUE(mContext.takeLastReadback(image));
					EXPECT_EQ(record.frameIndex, image.frameIndex);
					EXPECT_EQ(mBackend->mImage.rgbaPixels, image.rgbaPixels);
				}
				ExpectNoReadback(mContext);
				mBackend->mPresentError = 0;
				mBackend->mCaptureSucceeds = true;
				frame();
				EXPECT_EQ(attempts, mBackend->mCaptureCount);
				ExpectNoReadback(mContext);
			}
		}
	}
}

TEST_F(RenderingContextTest, InvalidatesUnreadImageAtCutoffEvenWhenNextCaptureFails)
{
	start();
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	frame();
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	ReadbackImage previous;
	ASSERT_TRUE(mContext.takeLastReadback(previous));
	EXPECT_EQ(1ULL, previous.frameIndex);
	frame();

	mBackend->mDeferPresentation = true;
	mBackend->mCaptureSucceeds = false;
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mContext.beginFrame();
	mContext.present();
	ExpectNoReadback(mContext);
	mContext.endFrame();
	EXPECT_EQ(FramePresentStatus::Succeeded, mContext.lastFrameTiming().status);
	ExpectNoReadback(mContext);
}

TEST_F(RenderingContextTest, RejectsUnavailableAndUnsupportedWithoutRegistering)
{
	mBackend->mReadbackSupported = false;
	EXPECT_EQ(ReadbackRequestResult::Unavailable, mContext.requestNextFrameReadback());
	start();
	EXPECT_EQ(ReadbackRequestResult::Unsupported, mContext.requestNextFrameReadback());
	mBackend->mAvailable = false;
	EXPECT_EQ(ReadbackRequestResult::Unavailable, mContext.requestNextFrameReadback());
	mBackend->mReadbackSupported = true;
	EXPECT_EQ(ReadbackRequestResult::Unavailable, mContext.requestNextFrameReadback());
	mBackend->mAvailable = true;
	frame();
	EXPECT_EQ(0U, mBackend->mCaptureCount);
	ExpectNoReadback(mContext);
}

TEST_F(RenderingContextTest, BlockedBackendStopsOnlyAfterARealResizeFails)
{
	start();
	mContext.resize(16, 12);
	mBackend->mAvailable.store(false);
	mContext.resize(0, 0);
	mContext.resize(16, 12);
	EXPECT_EQ(this, mContext.nativeWindowHandle());
	mContext.resize(24, 20);
	EXPECT_EQ(nullptr, mContext.nativeWindowHandle());
	start();
	EXPECT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
}

TEST_F(RenderingContextTest, FailedAndStoppedFramesDoNotReplayBorrowedInputs)
{
	auto image = std::make_unique<Image>();
	FillImage(*image);
	const auto input = ImageInput::borrow(*image);
	const auto submit = [&]()
	{
		mContext.submit({ input, { 1, 1, 2, 2 }, ScaleMode::Fixed });
		mContext.drawDebugText(0, 0, L"discard");
	};
	submit();
	frame();
	EXPECT_EQ(FramePresentStatus::Failed, mContext.lastFrameTiming().status);
	start();
	submit();
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mBackend->mAvailable = false;
	frame();
	frame();
	EXPECT_EQ(3ULL, mContext.lastFrameTiming().frameIndex);
	EXPECT_EQ(0U, mBackend->mPresentationCount);
	EXPECT_EQ(0U, mBackend->mCaptureCount);
	mBackend->mAvailable = true;
	mBackend->mOnBatch = [](const RenderBatch& _BATCH)
	{
		EXPECT_TRUE(_BATCH.commands.empty());
		EXPECT_TRUE(_BATCH.debugTexts.empty());
	};
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	frame();
	submit();
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mContext.stop();
	ExpectNoReadback(mContext);
	EXPECT_EQ(nullptr, mContext.nativeWindowHandle());
	EXPECT_EQ(ReadbackRequestResult::Unavailable, mContext.requestNextFrameReadback());
	submit();
	frame();
	EXPECT_EQ(FramePresentStatus::Failed, mContext.lastFrameTiming().status);
	image.reset();

	start();
	frame();
	EXPECT_EQ(6ULL, mContext.lastFrameTiming().frameIndex);
	EXPECT_EQ(FramePresentStatus::Succeeded, mContext.lastFrameTiming().status);
	EXPECT_EQ(1U, mBackend->mCaptureCount);
	EXPECT_EQ(2U, mBackend->mPresentationCount);
	ExpectNoReadback(mContext);
}

TEST_F(RenderingContextTest, ThrowingEndFrameFailsDeferredCaptureOnlyOnce)
{
	start();
	mBackend->mDeferPresentation = true;
	mBackend->mThrowOnEnd = true;
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mContext.beginFrame();
	mContext.present();
	EXPECT_THROW(mContext.endFrame(), std::bad_alloc);
	EXPECT_EQ(1ULL, mContext.lastFrameTiming().frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, mContext.lastFrameTiming().status);
	ExpectNoReadback(mContext);
	frame();
	EXPECT_EQ(2ULL, mContext.lastFrameTiming().frameIndex);
	EXPECT_EQ(FramePresentStatus::Succeeded, mContext.lastFrameTiming().status);
	ExpectNoReadback(mContext);
	EXPECT_EQ(1U, mBackend->mCaptureCount);
}

TEST_F(RenderingContextTest, StopCancelsDeferredCaptureAndPreservesAttemptNumber)
{
	start();
	mBackend->mDeferPresentation = true;
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mContext.beginFrame();
	mContext.present();
	ASSERT_EQ(1U, mBackend->mCaptureCount);
	mContext.stop();
	mContext.endFrame();
	EXPECT_EQ(1ULL, mContext.lastFrameTiming().frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, mContext.lastFrameTiming().status);
	EXPECT_EQ(0U, mBackend->mPresentationCount);
	ExpectNoReadback(mContext);
	start();
	frame();
	EXPECT_EQ(2ULL, mContext.lastFrameTiming().frameIndex);
	EXPECT_EQ(1U, mBackend->mPresentationCount);
	EXPECT_EQ(1U, mBackend->mCaptureCount);
	ExpectNoReadback(mContext);
}

TEST_F(RenderingContextTest, UsesExactCallTimesAndFinalizesEachAttemptOnce)
{
	const FrameTimingRecord initial = mContext.lastFrameTiming();
	EXPECT_EQ(0ULL, initial.frameIndex);
	EXPECT_EQ(FramePresentStatus::NotPresented, initial.status);
	EXPECT_EQ(0, initial.errorCode);

	mNow = TimePoint(std::chrono::milliseconds(1));
	mContext.beginFrame();
	mNow += std::chrono::milliseconds(2);
	mContext.present();
	const FrameTimingRecord beforeInit = mContext.lastFrameTiming();
	EXPECT_EQ(1ULL, beforeInit.frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, beforeInit.status);
	EXPECT_NE(0, beforeInit.errorCode);
	EXPECT_EQ(mNow, beforeInit.presentCallStartTime);
	EXPECT_EQ(mNow, beforeInit.presentCallEndTime);
	mContext.endFrame();

	start();
	mNow += std::chrono::milliseconds(1);
	const TimePoint frameStart = mNow;
	mContext.beginFrame();
	mBackend->mCallStart = frameStart + std::chrono::milliseconds(5);
	mBackend->mCallEnd = mBackend->mCallStart + std::chrono::milliseconds(2);
	mNow = mBackend->mCallEnd + std::chrono::milliseconds(4);
	mContext.present();
	const FrameTimingRecord immediate = mContext.lastFrameTiming();
	EXPECT_EQ(2ULL, immediate.frameIndex);
	EXPECT_EQ(FramePresentStatus::Succeeded, immediate.status);
	EXPECT_EQ(0, immediate.errorCode);
	EXPECT_LE(beforeInit.presentCallEndTime, immediate.frameStartTime);
	EXPECT_EQ(frameStart, immediate.frameStartTime);
	EXPECT_EQ(mBackend->mCallStart, immediate.presentCallStartTime);
	EXPECT_EQ(mBackend->mCallEnd, immediate.presentCallEndTime);
	mContext.endFrame();
	EXPECT_EQ(immediate.presentCallEndTime, mContext.lastFrameTiming().presentCallEndTime);

	mBackend->mDeferPresentation = true;
	mBackend->mBeginError = static_cast<__int32>(E_ACCESSDENIED);
	mBackend->mFailureTime = mNow + std::chrono::milliseconds(1);
	mContext.beginFrame();
	mNow = mBackend->mFailureTime;
	mContext.present();
	const FrameTimingRecord early = mContext.lastFrameTiming();
	EXPECT_EQ(3ULL, early.frameIndex);
	EXPECT_LE(immediate.presentCallEndTime, early.frameStartTime);
	EXPECT_LE(early.frameStartTime, early.presentCallStartTime);
	EXPECT_EQ(mNow, early.presentCallStartTime);
	EXPECT_EQ(mNow, early.presentCallEndTime);
	mContext.endFrame();
	EXPECT_EQ(mBackend->mBeginError, mContext.lastFrameTiming().errorCode);

	mBackend->mBeginError = 0;
	mBackend->mPresentError = static_cast<__int32>(E_FAIL);
	mBackend->mCallStart = mNow + std::chrono::milliseconds(3);
	mBackend->mCallEnd = mBackend->mCallStart + std::chrono::milliseconds(1);
	mContext.beginFrame();
	mContext.present();
	EXPECT_EQ(3ULL, mContext.lastFrameTiming().frameIndex);
	mNow = mBackend->mCallEnd + std::chrono::milliseconds(2);
	mContext.endFrame();
	const FrameTimingRecord deferred = mContext.lastFrameTiming();
	EXPECT_EQ(4ULL, deferred.frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, deferred.status);
	EXPECT_EQ(mBackend->mPresentError, deferred.errorCode);
	EXPECT_LE(early.presentCallEndTime, deferred.frameStartTime);
	EXPECT_LE(deferred.frameStartTime, deferred.presentCallStartTime);
	EXPECT_EQ(mBackend->mCallStart, deferred.presentCallStartTime);
	EXPECT_EQ(mBackend->mCallEnd, deferred.presentCallEndTime);
	EXPECT_LE(deferred.presentCallStartTime, deferred.presentCallEndTime);
	EXPECT_EQ(2U, mBackend->mPresentationCount);
}

TEST_F(RenderingContextTest, PreservesLockFailureWhenSurfaceBecomesUnavailable)
{
	start();
	mBackend->mDeferPresentation = true;
	mBackend->mBeginError = static_cast<__int32>(E_ACCESSDENIED);
	mBackend->mFailureTime = mNow + std::chrono::milliseconds(1);
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mContext.beginFrame();
	mBackend->mAvailable = false;
	mNow += std::chrono::milliseconds(5);
	EXPECT_EQ(ReadbackRequestResult::Unavailable, mContext.requestNextFrameReadback());
	mContext.present();
	const FrameTimingRecord failed = mContext.lastFrameTiming();
	EXPECT_EQ(FramePresentStatus::Failed, failed.status);
	EXPECT_EQ(mBackend->mBeginError, failed.errorCode);
	EXPECT_EQ(mBackend->mFailureTime, failed.presentCallStartTime);
	EXPECT_EQ(mBackend->mFailureTime, failed.presentCallEndTime);
	mContext.endFrame();
	EXPECT_EQ(1ULL, mContext.lastFrameTiming().frameIndex);
	EXPECT_EQ(0U, mBackend->mPresentationCount);
	EXPECT_EQ(0U, mBackend->mCaptureCount);
	ExpectNoReadback(mContext);
}

TEST_F(RenderingContextTest, ManagedInputsHoldOneOwnerPerUseUntilDeferredConsumption)
{
	Isatronia::Memory::IFMemory memory;
	Isatronia::TestSupport::ImageLifetime trace;
	start();
	Image external;
	FillImage(external);
	auto a = memory.create<Image>();
	auto b = memory.create<Image>();
	FillImage(*a);
	FillImage(*b);
	const Isatronia::Memory::ObjectID idA = a.id();
	const Isatronia::Memory::ObjectID idB = b.id();
	external.setId(idA);
	const ImageInput borrowed = ImageInput::borrow(external);
	mContext.submit({ a, {} });
	EXPECT_TRUE(mContext.submit({ a, a, 0.0 }, {}));
	EXPECT_TRUE(mContext.submit({ a, b, 1.0 }, {}));
	EXPECT_TRUE(mContext.submit({ borrowed, b, 0.5 }, {}));
	EXPECT_TRUE(mContext.submit({ a, borrowed, 0.5 }, {}));
	EXPECT_TRUE(mContext.submit({ borrowed, borrowed, 0.5 }, {}));
	trace.check(memory, idA, 6, 0);
	trace.check(memory, idB, 3, 0);
	a.reset();
	b.reset();
	trace.check(memory, idA, 5, 0);
	trace.check(memory, idB, 2, 0);
	mBackend->mDeferPresentation = true;
	mBackend->mThrowOnEnd = true;
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		ASSERT_EQ(6U, _BATCH.commands.size());
		trace.check(memory, idA, 5, 0);
		trace.check(memory, idB, 2, 0);
		EXPECT_EQ(0U, std::get<CrossfadeCommand>(_BATCH.commands[3]).effect.first.managedId());
		EXPECT_EQ(&external, std::get<CrossfadeCommand>(_BATCH.commands[4]).effect.second.get());
	};
	mContext.beginFrame();
	mContext.present();
	trace.check(memory, idA, 0, 1);
	trace.check(memory, idB, 0, 1);
	EXPECT_THROW(mContext.endFrame(), std::bad_alloc);
	EXPECT_TRUE(external.isLoaded());
}

TEST_F(RenderingContextTest, ManagedPairValidationAndPartialCopyFailureLeaveNoOwners)
{
	Isatronia::Memory::IFMemory memory;
	Isatronia::Memory::Detail::Access::limit(memory, 2, 2, 2);
	Isatronia::TestSupport::ImageLifetime trace;
	start();
	auto a = memory.create<Image>();
	auto b = memory.create<Image>();
	FillImage(*a);
	FillImage(*b);
	const Isatronia::Memory::ObjectID id = a.id();
	EXPECT_THROW((void)mContext.submit({ a, a, 0.5 }, {}), std::overflow_error);
	EXPECT_FALSE(mContext.submit({ a, b, std::numeric_limits<double>::quiet_NaN() }, {}));
	EXPECT_FALSE(mContext.submit({ {}, b, 1.0 }, {}));
	Isatronia::TestSupport::PopulateSolidImage(*b, 2, 1, 0, 0, 0, 255);
	EXPECT_FALSE(mContext.submit({ a, b, 0.0 }, {}));
	trace.check(memory, id, 1, 0);
	trace.check(memory, b.id(), 1, 0);
	mBackend->mOnBatch = [](const RenderBatch& _BATCH) { EXPECT_TRUE(_BATCH.commands.empty()); };
	frame();
}

TEST_F(RenderingContextTest, ManagedInvalidationDropsWholePairAndKeepsNextDraw)
{
	Isatronia::Memory::IFMemory memory;
	Isatronia::TestSupport::ImageLifetime trace;
	start();
	Image external;
	FillImage(external);
	for (__int32 mode = 0; 3 > mode; ++mode)
	{
		auto a = memory.create<Image>();
		auto b = memory.create<Image>();
		FillImage(*a);
		FillImage(*b);
		const Isatronia::Memory::ObjectID idA = a.id();
		const Isatronia::Memory::ObjectID idB = b.id();
		EXPECT_TRUE(mContext.submit({ a, b, 0.0 }, {}));
		mContext.submit({ Isatronia::Rendering::ImageInput::borrow(external), {} });
		if (0 == mode)
			b->setLoadState(false);
		else if (1 == mode)
			FillImage(*b, 2);
		else
			Isatronia::TestSupport::PopulateSolidImage(*b, 2, 1, 0, 0, 0, 255);
		a.reset();
		b.reset();
		mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
		{
			ASSERT_EQ(1U, _BATCH.commands.size());
			EXPECT_EQ(&external, std::get<RenderCommand2D>(_BATCH.commands.front()).image.get());
		};
		frame();
		trace.check(memory, idA, 0, 1);
		trace.check(memory, idB, 0, 1);
	}
}

TEST_F(RenderingContextTest, ManagedLastReleaseCanReenterBothLocksAcrossThreads)
{
	Isatronia::Memory::IFMemory memory;
	for (__int32 mode = 0; 5 > mode; ++mode)
	{
		start();
		auto a = memory.create<Image>();
		FillImage(*a);
		const Isatronia::Memory::ObjectID id = a.id();
		EXPECT_TRUE(mContext.submit({ a, a, 0.5 }, {}));
		a.reset();
		std::jthread consumer([&]()
		{
			Isatronia::TestSupport::ImageLifetime trace;
			trace.check(memory, id, 2, 0);
			trace.mOnRelease = [&]()
			{
				(void)mContext.lastFrameTiming();
				mContext.resize(8, 8);
			};
			if (0 == mode)
				mContext.stop();
			else if (1 == mode)
			{
				mBackend->mAvailable = false;
				mContext.resize(9, 9);
			}
			else if (2 == mode)
			{
				mBackend->mOnBatch = [](const RenderBatch&) { throw std::bad_alloc(); };
				mContext.beginFrame();
				EXPECT_THROW(mContext.present(), std::bad_alloc);
				mContext.endFrame();
				mBackend->mOnBatch = {};
			}
			else
			{
				mBackend->mAvailable = 3 != mode;
				frame();
			}
			trace.check(memory, id, 0, 1);
			mContext.stop();
		});
		consumer.join();
	}
}

TEST_F(RenderingContextTest, ManagedCutoffKeepsNextBatchAndStopClearsDeferredWork)
{
	Isatronia::Memory::IFMemory memory;
	Isatronia::TestSupport::ImageLifetime trace;
	start();
	auto a = memory.create<Image>();
	auto b = memory.create<Image>();
	FillImage(*a);
	FillImage(*b);
	const Isatronia::Memory::ObjectID idA = a.id();
	const Isatronia::Memory::ObjectID idB = b.id();
	mContext.submit({ std::move(a), {} });
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		EXPECT_EQ(1U, _BATCH.commands.size());
		mContext.submit({ std::move(b), {} });
		EXPECT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
		throw std::bad_alloc();
	};
	mContext.beginFrame();
	EXPECT_THROW(mContext.present(), std::bad_alloc);
	mContext.endFrame();
	trace.check(memory, idA, 0, 1);
	trace.check(memory, idB, 1, 0);
	mBackend->mOnBatch = [&](const RenderBatch& _BATCH)
	{
		ASSERT_EQ(1U, _BATCH.commands.size());
		EXPECT_EQ(idB, std::get<RenderCommand2D>(_BATCH.commands[0]).image.managedId());
		EXPECT_TRUE(_BATCH.captureReadback);
	};
	mBackend->mDeferPresentation = true;
	mContext.beginFrame();
	mContext.present();
	trace.check(memory, idB, 0, 1);
	auto c = memory.create<Image>();
	FillImage(*c);
	const Isatronia::Memory::ObjectID idC = c.id();
	mContext.submit({ std::move(c), {} });
	mContext.drawDebugText(0, 0, L"discard");
	EXPECT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mContext.stop();
	mContext.stop();
	trace.check(memory, idC, 0, 1);
	EXPECT_EQ(2ULL, mContext.lastFrameTiming().frameIndex);
	EXPECT_EQ(FramePresentStatus::Failed, mContext.lastFrameTiming().status);
	start();
	mBackend->mOnBatch = [](const RenderBatch& _BATCH)
	{
		EXPECT_TRUE(_BATCH.commands.empty());
		EXPECT_TRUE(_BATCH.debugTexts.empty());
		EXPECT_FALSE(_BATCH.captureReadback);
	};
	frame();
	ExpectNoReadback(mContext);
}
