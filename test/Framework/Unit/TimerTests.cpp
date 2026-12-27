//--------------------------------------------------------------------------------------
// File: TimerTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <chrono>

#include "Isatronia/Framework/Timer.h"

namespace
{
	using Isatronia::Framework::Duration;
	using Isatronia::Framework::TimePoint;
	using Isatronia::Framework::Timer;

	const TimePoint g_t0 = TimePoint(std::chrono::seconds(100));
} // namespace

TEST(Timer, InitialState)
{
	Timer timer(g_t0);
	EXPECT_FALSE(timer.isStopped());
	EXPECT_EQ(Duration::zero(), timer.totalTime(g_t0));
	EXPECT_EQ(Duration::zero(), timer.deltaTime(g_t0));
	EXPECT_EQ(Duration::zero(), timer.pausedTime(g_t0));
}

TEST(Timer, ClampsBeforeBase)
{
	Timer timer(g_t0);
	EXPECT_EQ(Duration::zero(), timer.totalTime(g_t0 - std::chrono::milliseconds(25)));
	EXPECT_EQ(Duration::zero(), timer.deltaTime(g_t0 - std::chrono::milliseconds(25)));
	EXPECT_EQ(Duration::zero(), timer.pausedTime(g_t0 - std::chrono::milliseconds(25)));
}

TEST(Timer, NonMutatingReadsAndSign)
{
	Timer timer(g_t0);
	EXPECT_EQ(std::chrono::milliseconds(100), timer.totalTime(g_t0 + std::chrono::milliseconds(100)));
	EXPECT_EQ(std::chrono::milliseconds(100), timer.deltaTime(g_t0 + std::chrono::milliseconds(100)));
	EXPECT_EQ(std::chrono::milliseconds(250), timer.totalTime(g_t0 + std::chrono::milliseconds(250)));
	EXPECT_EQ(std::chrono::milliseconds(250), timer.deltaTime(g_t0 + std::chrono::milliseconds(250)));

	timer.sign(g_t0 + std::chrono::milliseconds(200));
	EXPECT_EQ(std::chrono::milliseconds(300), timer.totalTime(g_t0 + std::chrono::milliseconds(300)));
	EXPECT_EQ(std::chrono::milliseconds(100), timer.deltaTime(g_t0 + std::chrono::milliseconds(300)));
}

TEST(Timer, StopStartPauseAccumulation)
{
	Timer timer(g_t0);
	timer.sign(g_t0 + std::chrono::milliseconds(200));

	const TimePoint tStop1 = g_t0 + std::chrono::milliseconds(400);
	timer.stop(tStop1);
	EXPECT_TRUE(timer.isStopped());
	timer.stop(tStop1 + std::chrono::milliseconds(150));
	EXPECT_EQ(std::chrono::milliseconds(400), timer.totalTime(tStop1 + std::chrono::milliseconds(500)));
	EXPECT_EQ(std::chrono::milliseconds(200), timer.deltaTime(tStop1 + std::chrono::milliseconds(500)));
	EXPECT_EQ(std::chrono::milliseconds(500), timer.pausedTime(tStop1 + std::chrono::milliseconds(500)));

	const TimePoint tResume1 = tStop1 + std::chrono::milliseconds(600);
	timer.start(tResume1);
	EXPECT_FALSE(timer.isStopped());
	timer.start(tResume1 + std::chrono::milliseconds(200));
	EXPECT_EQ(std::chrono::milliseconds(600), timer.pausedTime(tResume1 + std::chrono::milliseconds(300)));
	EXPECT_EQ(std::chrono::milliseconds(500), timer.totalTime(tResume1 + std::chrono::milliseconds(100)));
	EXPECT_EQ(std::chrono::milliseconds(300), timer.deltaTime(tResume1 + std::chrono::milliseconds(100)));

	const TimePoint tStop2 = tResume1 + std::chrono::milliseconds(200);
	timer.stop(tStop2);
	const TimePoint tResume2 = tStop2 + std::chrono::milliseconds(400);
	EXPECT_EQ(std::chrono::milliseconds(1000), timer.pausedTime(tResume2));
	timer.start(tResume2);
	EXPECT_EQ(std::chrono::milliseconds(1000), timer.pausedTime(tResume2 + std::chrono::milliseconds(50)));
	EXPECT_EQ(std::chrono::milliseconds(650), timer.totalTime(tResume2 + std::chrono::milliseconds(50)));
	EXPECT_EQ(std::chrono::milliseconds(450), timer.deltaTime(tResume2 + std::chrono::milliseconds(50)));
}

TEST(Timer, StopSignStartBoundary)
{
	Timer boundaryTimer(g_t0);
	const TimePoint t1 = g_t0 + std::chrono::milliseconds(300);
	const TimePoint t2 = g_t0 + std::chrono::milliseconds(500);
	const TimePoint t3 = g_t0 + std::chrono::milliseconds(900);
	const TimePoint t4 = g_t0 + std::chrono::milliseconds(950);

	boundaryTimer.stop(t1);
	boundaryTimer.sign(t2);
	EXPECT_EQ(Duration::zero(), boundaryTimer.deltaTime(t3));
	boundaryTimer.start(t3);
	EXPECT_EQ(t4 - t3, boundaryTimer.deltaTime(t4));
	EXPECT_EQ((t1 - g_t0) + (t4 - t3), boundaryTimer.totalTime(t4));
}

TEST(Timer, FrameBeginAndReset)
{
	Timer timer(g_t0);
	const TimePoint tFrame = g_t0 + std::chrono::milliseconds(1234);
	timer.frameBegin(tFrame);
	EXPECT_EQ(tFrame, timer.frameBeginTime());

	const TimePoint tReset = g_t0 + std::chrono::seconds(10);
	timer.stop(tReset - std::chrono::milliseconds(50));
	timer.reset(tReset);
	EXPECT_FALSE(timer.isStopped());
	EXPECT_EQ(Duration::zero(), timer.pausedTime(tReset + std::chrono::milliseconds(100)));
	EXPECT_EQ(Duration::zero(), timer.totalTime(tReset));
	EXPECT_EQ(Duration::zero(), timer.deltaTime(tReset));
	EXPECT_EQ(tReset, timer.frameBeginTime());
	EXPECT_EQ(std::chrono::milliseconds(75), timer.totalTime(tReset + std::chrono::milliseconds(75)));
	EXPECT_EQ(std::chrono::milliseconds(75), timer.deltaTime(tReset + std::chrono::milliseconds(75)));
}
