//--------------------------------------------------------------------------------------
// File: FramePacerTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <chrono>
#include <limits>
#include <stdexcept>
#include <string>

#include "Isatronia/Platform/FramePacer.h"

namespace
{
	using Isatronia::Framework::Clock;
	using Isatronia::Framework::Duration;
	using Isatronia::Framework::TimePoint;
	using Isatronia::Windows::FramePacer;

	const TimePoint g_t0 = TimePoint(std::chrono::seconds(400));

	struct RateCase
	{
		unsigned __int32 fps;
		const char* label;
	};

	unsigned __int64 AbsTickDiff(TimePoint _A, TimePoint _B)
	{
		const __int64 diff = (_A >= _B) ? (_A - _B).count() : (_B - _A).count();
		return static_cast<unsigned __int64>(diff);
	}

	TimePoint ComputeExpectedDeadline(TimePoint epoch, unsigned __int32 targetFps, unsigned __int64 step)
	{
		static_assert(1 == Clock::period::num, "Expected unit numerator steady_clock period.");
		constexpr unsigned __int64 ticksPerSecond = static_cast<unsigned __int64>(Clock::period::den);
		const unsigned __int64 fps = static_cast<unsigned __int64>(targetFps);
		const unsigned __int64 wholeSeconds = step / fps;
		const unsigned __int64 remSteps = step % fps;
		const unsigned __int64 remTicks = (remSteps * ticksPerSecond + (fps / 2)) / fps;
		const unsigned __int64 totalTicks = wholeSeconds * ticksPerSecond + remTicks;
		return epoch + Duration(static_cast<Duration::rep>(totalTicks));
	}

	unsigned __int64 FindFirstStepAfter(TimePoint epoch, unsigned __int32 targetFps, TimePoint now)
	{
		if (now < epoch)
		{
			return 1;
		}
		static_assert(1 == Clock::period::num, "Expected unit numerator steady_clock period.");
		constexpr unsigned __int64 ticksPerSecond = static_cast<unsigned __int64>(Clock::period::den);
		const unsigned __int64 fps = static_cast<unsigned __int64>(targetFps);
		const unsigned __int64 elapsedTicks = static_cast<unsigned __int64>((now - epoch).count());
		const unsigned __int64 wholeSeconds = elapsedTicks / ticksPerSecond;
		const unsigned __int64 remTicks = elapsedTicks % ticksPerSecond;
		unsigned __int64 step = wholeSeconds * fps + (remTicks * fps) / ticksPerSecond;
		if (0 == step)
		{
			step = 1;
		}
		while (ComputeExpectedDeadline(epoch, targetFps, step) <= now)
		{
			++step;
		}
		while (1 < step && ComputeExpectedDeadline(epoch, targetFps, step - 1) > now)
		{
			--step;
		}
		return step;
	}

	class FramePacerRates : public testing::TestWithParam<RateCase>
	{
	};
} // namespace

TEST_P(FramePacerRates, ExactOneSecondGrid)
{
	const unsigned __int32 fps = GetParam().fps;
	FramePacer pacer(fps);
	pacer.reset(g_t0);
	EXPECT_EQ(fps, pacer.targetFrameRate());

	TimePoint lastConsumedDeadline = g_t0;
	for (unsigned __int64 step = 1; step <= static_cast<unsigned __int64>(fps); ++step)
	{
		const TimePoint expected = ComputeExpectedDeadline(g_t0, fps, step);
		const TimePoint actual = pacer.nextDeadline();
		EXPECT_GE(1ULL, AbsTickDiff(actual, expected));
		EXPECT_FALSE(pacer.tryConsumeFrame(actual - Duration(1)));
		EXPECT_TRUE(pacer.tryConsumeFrame(actual));
		EXPECT_FALSE(pacer.tryConsumeFrame(actual));
		lastConsumedDeadline = actual;
	}

	EXPECT_GE(1ULL, AbsTickDiff(lastConsumedDeadline, g_t0 + std::chrono::seconds(1)));
	EXPECT_EQ(0ULL, pacer.overrunCount());
}

TEST_P(FramePacerRates, OffGridOverrunStaysOnGrid)
{
	const unsigned __int32 fps = GetParam().fps;
	FramePacer pacer(fps);
	pacer.reset(g_t0);
	ASSERT_TRUE(pacer.tryConsumeFrame(pacer.nextDeadline()));

	const TimePoint overrunTime = g_t0 + std::chrono::milliseconds(255);
	const unsigned __int64 expectedStep = FindFirstStepAfter(g_t0, fps, overrunTime);
	const TimePoint expectedNext = ComputeExpectedDeadline(g_t0, fps, expectedStep);
	const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, fps, 1);

	EXPECT_TRUE(pacer.tryConsumeFrame(overrunTime));
	EXPECT_EQ(1ULL, pacer.overrunCount());
	EXPECT_FALSE(pacer.tryConsumeFrame(overrunTime));
	EXPECT_GT(pacer.nextDeadline(), overrunTime);
	EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedNext));
	EXPECT_NE(pacer.nextDeadline(), reanchoredNext);
}

TEST_P(FramePacerRates, LongStallStaysOnGrid)
{
	const unsigned __int32 fps = GetParam().fps;
	FramePacer pacer(fps);
	pacer.reset(g_t0);
	ASSERT_TRUE(pacer.tryConsumeFrame(pacer.nextDeadline()));

	const TimePoint overrunTime = g_t0 + std::chrono::milliseconds(10005);
	const unsigned __int64 expectedStep = FindFirstStepAfter(g_t0, fps, overrunTime);
	const TimePoint expectedNext = ComputeExpectedDeadline(g_t0, fps, expectedStep);
	const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, fps, 1);

	EXPECT_TRUE(pacer.tryConsumeFrame(overrunTime));
	EXPECT_EQ(1ULL, pacer.overrunCount());
	EXPECT_FALSE(pacer.tryConsumeFrame(overrunTime));
	EXPECT_GT(pacer.nextDeadline(), overrunTime);
	EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedNext));
	EXPECT_NE(pacer.nextDeadline(), reanchoredNext);
}

TEST_P(FramePacerRates, ConsecutiveOverrunsRecoverToOneSecondGrid)
{
	const unsigned __int32 fps = GetParam().fps;
	FramePacer pacer(fps);
	pacer.reset(g_t0);
	ASSERT_TRUE(pacer.tryConsumeFrame(pacer.nextDeadline()));

	const TimePoint overrunTimes[3] = {
		g_t0 + std::chrono::milliseconds(255),
		g_t0 + std::chrono::milliseconds(517),
		g_t0 + std::chrono::milliseconds(789)
	};
	for (size_t idx = 0; idx < 3; ++idx)
	{
		const TimePoint overrunTime = overrunTimes[idx];
		const unsigned __int64 expectedStep = FindFirstStepAfter(g_t0, fps, overrunTime);
		const TimePoint expectedNext = ComputeExpectedDeadline(g_t0, fps, expectedStep);
		const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, fps, 1);
		EXPECT_TRUE(pacer.tryConsumeFrame(overrunTime));
		EXPECT_EQ(idx + 1, pacer.overrunCount());
		EXPECT_FALSE(pacer.tryConsumeFrame(overrunTime));
		EXPECT_GT(pacer.nextDeadline(), overrunTime);
		EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedNext));
		EXPECT_NE(pacer.nextDeadline(), reanchoredNext);
	}

	const TimePoint oneSecondTarget = g_t0 + std::chrono::seconds(1);
	TimePoint lastDeadline = overrunTimes[2];
	while (pacer.nextDeadline() <= oneSecondTarget + Duration(1))
	{
		const TimePoint deadline = pacer.nextDeadline();
		EXPECT_TRUE(pacer.tryConsumeFrame(deadline));
		lastDeadline = deadline;
	}
	EXPECT_GE(1ULL, AbsTickDiff(lastDeadline, oneSecondTarget));
	EXPECT_EQ(3ULL, pacer.overrunCount());
}

INSTANTIATE_TEST_SUITE_P(
	,
	FramePacerRates,
	testing::Values(
		RateCase{ 60, "Fps60" },
		RateCase{ 144, "Fps144" },
		RateCase{ 240, "Fps240" }),
	[](const testing::TestParamInfo<RateCase>& info)
	{
		return std::string(info.param.label);
	});

TEST(FramePacer, OnGridAndNearDeadlineOverrunAt60Fps)
{
	const unsigned __int64 oneMsTicks =
		static_cast<unsigned __int64>(std::chrono::duration_cast<Duration>(std::chrono::milliseconds(1)).count());

	// On-grid overrun at t0 + 250ms -> step 16.
	{
		FramePacer pacer(60);
		pacer.reset(g_t0);
		ASSERT_TRUE(pacer.tryConsumeFrame(pacer.nextDeadline()));

		const TimePoint overrunTime = g_t0 + std::chrono::milliseconds(250);
		const TimePoint expectedNext = ComputeExpectedDeadline(g_t0, 60, 16);
		EXPECT_TRUE(pacer.tryConsumeFrame(overrunTime));
		EXPECT_EQ(1ULL, pacer.overrunCount());
		EXPECT_FALSE(pacer.tryConsumeFrame(overrunTime));
		EXPECT_GT(pacer.nextDeadline(), overrunTime);
		EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedNext));
	}

	// Off-grid overrun differs from re-anchor by > 1ms.
	{
		FramePacer pacer(60);
		pacer.reset(g_t0);
		ASSERT_TRUE(pacer.tryConsumeFrame(pacer.nextDeadline()));

		const TimePoint overrunTime = g_t0 + std::chrono::milliseconds(255);
		const TimePoint expectedNext = ComputeExpectedDeadline(g_t0, 60, 16);
		const TimePoint reanchoredNext = overrunTime + Duration(16666667);
		EXPECT_TRUE(pacer.tryConsumeFrame(overrunTime));
		EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedNext));
		EXPECT_LT(oneMsTicks, AbsTickDiff(pacer.nextDeadline(), reanchoredNext));
	}

	// Near-deadline overrun at t0 + 266ms -> still step 16.
	{
		FramePacer pacer(60);
		pacer.reset(g_t0);
		ASSERT_TRUE(pacer.tryConsumeFrame(pacer.nextDeadline()));

		const TimePoint overrunTime = g_t0 + std::chrono::milliseconds(266);
		const TimePoint expectedNext = ComputeExpectedDeadline(g_t0, 60, 16);
		EXPECT_TRUE(pacer.tryConsumeFrame(overrunTime));
		EXPECT_EQ(1ULL, pacer.overrunCount());
		EXPECT_FALSE(pacer.tryConsumeFrame(overrunTime));
		EXPECT_GT(pacer.nextDeadline(), overrunTime);
		EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedNext));
	}

	// Long stall differs from re-anchor by > 1ms.
	{
		FramePacer pacer(60);
		pacer.reset(g_t0);
		ASSERT_TRUE(pacer.tryConsumeFrame(pacer.nextDeadline()));

		const TimePoint overrunTime = g_t0 + std::chrono::milliseconds(10005);
		const TimePoint expectedNext = ComputeExpectedDeadline(g_t0, 60, 601);
		const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, 60, 1);
		EXPECT_TRUE(pacer.tryConsumeFrame(overrunTime));
		EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedNext));
		EXPECT_LT(oneMsTicks, AbsTickDiff(pacer.nextDeadline(), reanchoredNext));
	}
}

TEST(FramePacer, ResetAndSetTargetFrameRateReanchor)
{
	FramePacer pacer(60);
	pacer.reset(g_t0);
	ASSERT_TRUE(pacer.tryConsumeFrame(g_t0 + std::chrono::milliseconds(255)));
	EXPECT_EQ(1ULL, pacer.overrunCount());

	const TimePoint tReset = g_t0 + std::chrono::seconds(2);
	pacer.reset(tReset);
	EXPECT_EQ(0ULL, pacer.overrunCount());
	EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), ComputeExpectedDeadline(tReset, 60, 1)));

	const TimePoint tSwitch = tReset + std::chrono::milliseconds(500);
	pacer.setTargetFrameRate(144, tSwitch);
	EXPECT_EQ(144U, pacer.targetFrameRate());
	EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), ComputeExpectedDeadline(tSwitch, 144, 1)));
}

TEST(FramePacer, PauseResumeIdempotentNoReplay)
{
	FramePacer pacer(60);
	pacer.reset(g_t0);
	const TimePoint tPause = g_t0 + std::chrono::milliseconds(100);
	pacer.pause(tPause);
	EXPECT_TRUE(pacer.isPaused());
	pacer.pause(tPause + std::chrono::seconds(1));
	EXPECT_TRUE(pacer.isPaused());

	const TimePoint tResume = tPause + std::chrono::seconds(5);
	EXPECT_FALSE(pacer.tryConsumeFrame(tResume));

	pacer.resume(tResume);
	EXPECT_FALSE(pacer.isPaused());
	EXPECT_FALSE(pacer.tryConsumeFrame(tResume));

	const TimePoint expectedAfterResume = ComputeExpectedDeadline(tResume, 60, 1);
	EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedAfterResume));

	pacer.resume(tResume + std::chrono::milliseconds(200));
	EXPECT_GE(1ULL, AbsTickDiff(pacer.nextDeadline(), expectedAfterResume));
}

TEST(FramePacer, RejectsZeroFrameRate)
{
	EXPECT_THROW((void)FramePacer(0), std::invalid_argument);
	FramePacer validPacer(60);
	EXPECT_THROW(validPacer.setTargetFrameRate(0), std::invalid_argument);
	EXPECT_EQ(60U, validPacer.targetFrameRate());
}

TEST(FramePacer, MaxTargetFrameRateBoundary)
{
	const unsigned __int32 maxFps = FramePacer::maxTargetFrameRate();
	const unsigned __int64 expectedMaxFps =
		((std::numeric_limits<unsigned __int32>::max)() < static_cast<unsigned __int64>(Clock::period::den))
			? static_cast<unsigned __int64>((std::numeric_limits<unsigned __int32>::max)())
			: static_cast<unsigned __int64>(Clock::period::den);
	ASSERT_GT(maxFps, 0U);
	EXPECT_EQ(expectedMaxFps, static_cast<unsigned __int64>(maxFps));

	FramePacer maxPacer(maxFps);
	maxPacer.reset(g_t0);
	EXPECT_EQ(Duration(1), maxPacer.frameInterval());
	const TimePoint d1 = maxPacer.nextDeadline();
	EXPECT_TRUE(maxPacer.tryConsumeFrame(d1));
	EXPECT_GT(maxPacer.nextDeadline(), d1);

	const unsigned __int32 uint32Max = (std::numeric_limits<unsigned __int32>::max)();
	if (maxFps < uint32Max)
	{
		const unsigned __int32 invalidRates[2] = { maxFps + 1U, uint32Max };
		for (size_t idx = 0; idx < 2; ++idx)
		{
			const unsigned __int32 badFps = invalidRates[idx];
			EXPECT_THROW((void)FramePacer(badFps), std::invalid_argument);
			FramePacer validPacer(144);
			EXPECT_THROW(validPacer.setTargetFrameRate(badFps), std::invalid_argument);
			EXPECT_EQ(144U, validPacer.targetFrameRate());
		}
	}
}
