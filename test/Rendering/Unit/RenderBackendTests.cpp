//--------------------------------------------------------------------------------------
// File: RenderBackendTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Support/TestBackend.h"

#include <gtest/gtest.h>

#include <chrono>

namespace
{
	using Isatronia::Rendering::BackendCapability;
	using Isatronia::Rendering::BackendType;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderBatch;
	using Isatronia::Rendering::RequestReadback;
	using Isatronia::TestSupport::TestBackend;
}

TEST(RenderBackend, AvailabilityPrecedesReadbackSupport)
{
	TestBackend backend;
	RenderBatch batch;
	backend.mReadbackSupported = false;
	EXPECT_EQ(ReadbackRequestResult::Unavailable, RequestReadback(backend, batch));
	EXPECT_FALSE(batch.captureReadback);

	backend.initialize(nullptr, 1, 1);
	EXPECT_EQ(ReadbackRequestResult::Unsupported, RequestReadback(backend, batch));
	EXPECT_FALSE(batch.captureReadback);
	backend.beginFrame();
	ASSERT_TRUE(backend.present(batch));
	EXPECT_FALSE(backend.endFrame());
	EXPECT_EQ(0U, backend.mCaptureCount);

	backend.stop();
	backend.mReadbackSupported = true;
	EXPECT_EQ(ReadbackRequestResult::Unavailable, RequestReadback(backend, batch));
	EXPECT_FALSE(batch.captureReadback);
}

TEST(RenderBackend, RepeatedRequestsShareOneCapture)
{
	TestBackend backend;
	backend.initialize(nullptr, 1, 1);
	EXPECT_FALSE(backend.supports(BackendCapability::FrameBufferFetch));
	RenderBatch batch;
	ASSERT_EQ(ReadbackRequestResult::Accepted, RequestReadback(backend, batch));
	ASSERT_EQ(ReadbackRequestResult::Accepted, RequestReadback(backend, batch));
	EXPECT_EQ(0U, backend.mCaptureCount);

	backend.beginFrame();
	const auto result = backend.present(batch);
	ASSERT_TRUE(result);
	ASSERT_TRUE(result->readback);
	EXPECT_EQ(backend.mImage.rgbaPixels, result->readback->rgbaPixels);
	EXPECT_FALSE(backend.endFrame());
	EXPECT_EQ(1U, backend.mCaptureCount);

	backend.beginFrame();
	const auto next = backend.present({});
	ASSERT_TRUE(next);
	EXPECT_FALSE(next->readback);
	EXPECT_FALSE(backend.endFrame());
	EXPECT_EQ(1U, backend.mCaptureCount);
	EXPECT_EQ(2U, backend.mPresentationCount);
}

TEST(RenderBackend, CaptureAndPresentationHaveIndependentOutcomes)
{
	TestBackend backend;
	backend.initialize(nullptr, 1, 1);
	backend.mCaptureSucceeds = false;
	RenderBatch batch;
	ASSERT_EQ(ReadbackRequestResult::Accepted, RequestReadback(backend, batch));
	backend.beginFrame();
	const auto first = backend.present(batch);
	ASSERT_TRUE(first);
	EXPECT_EQ(0, first->errorCode);
	EXPECT_FALSE(first->readback);
	EXPECT_FALSE(backend.endFrame());

	backend.mCaptureSucceeds = true;
	backend.mPresentError = static_cast<__int32>(E_FAIL);
	RenderBatch retry;
	ASSERT_EQ(ReadbackRequestResult::Accepted, RequestReadback(backend, retry));
	backend.beginFrame();
	const auto second = backend.present(retry);
	ASSERT_TRUE(second);
	EXPECT_EQ(backend.mPresentError, second->errorCode);
	// Raw capture is available to the context, which must discard it on presentation failure.
	EXPECT_TRUE(second->readback);
	EXPECT_FALSE(backend.endFrame());
	EXPECT_EQ(2U, backend.mCaptureCount);
}

TEST(RenderBackend, EarlyFailureAndDeferredPresentationFinalizeOnce)
{
	TestBackend backend;
	backend.mType = BackendType::DDraw;
	backend.mDeferPresentation = true;
	backend.mReadbackSupported = false;
	backend.initialize(nullptr, 1, 1);
	backend.mFailureTime += std::chrono::milliseconds(1);
	backend.mBeginError = static_cast<__int32>(E_FAIL);
	backend.beginFrame();
	const auto early = backend.present({});
	ASSERT_TRUE(early);
	EXPECT_EQ(backend.mBeginError, early->errorCode);
	EXPECT_EQ(backend.mFailureTime, early->presentCallStartTime);
	EXPECT_EQ(backend.mFailureTime, early->presentCallEndTime);
	EXPECT_FALSE(backend.endFrame());
	EXPECT_EQ(0U, backend.mPresentationCount);

	backend.mBeginError = 0;
	backend.mCallStart = backend.mFailureTime + std::chrono::milliseconds(1);
	backend.mCallEnd = backend.mCallStart + std::chrono::milliseconds(3);
	backend.beginFrame();
	EXPECT_FALSE(backend.present({}));
	EXPECT_EQ(0U, backend.mPresentationCount);
	const auto finalResult = backend.endFrame();
	ASSERT_TRUE(finalResult);
	EXPECT_EQ(0, finalResult->errorCode);
	EXPECT_EQ(backend.mCallStart, finalResult->presentCallStartTime);
	EXPECT_EQ(backend.mCallEnd, finalResult->presentCallEndTime);
	EXPECT_EQ(1U, backend.mPresentationCount);
}

TEST(RenderBackend, StopDiscardsPendingPresentation)
{
	TestBackend backend;
	backend.mDeferPresentation = true;
	backend.initialize(nullptr, 1, 1);
	backend.beginFrame();
	ASSERT_FALSE(backend.present({}));
	backend.stop();
	backend.stop();
	EXPECT_FALSE(backend.endFrame());
	EXPECT_EQ(0U, backend.mPresentationCount);
	EXPECT_FALSE(backend.isAvailable());
}
