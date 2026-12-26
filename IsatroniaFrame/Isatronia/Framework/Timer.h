//--------------------------------------------------------------------------------------
// File: Timer.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include <chrono>

namespace Isatronia::Framework
{
	using Clock = std::chrono::steady_clock;
	using TimePoint = Clock::time_point;
	using Duration = Clock::duration;
	using Seconds = std::chrono::duration<double>;
	using FloatSeconds = std::chrono::duration<float>;
	using Milliseconds = std::chrono::duration<double, std::milli>;
	using Nanoseconds = std::chrono::nanoseconds;

	class Timer
	{
	public:
		Timer();
		explicit Timer(TimePoint initialTime);

		Duration totalTime() const;
		Duration totalTime(TimePoint now) const;
		Duration deltaTime() const;
		Duration deltaTime(TimePoint now) const;
		Duration pausedTime() const;
		Duration pausedTime(TimePoint now) const;
		TimePoint frameBeginTime() const;
		bool isStopped() const;

		void reset();	// call before msg loop
		void reset(TimePoint now);
		void start();	// call when unpaused
		void start(TimePoint now);
		void stop();	// call when paused
		void stop(TimePoint now);
		void sign();	// set a mark used to calculate delta time
		void sign(TimePoint now);
		void frameBegin();	// call when a frame calculation begins
		void frameBegin(TimePoint now);

	private:
		TimePoint _mBaseTime;
		TimePoint _mPrevTime;
		TimePoint _mStopTime;
		TimePoint _mFrameBeginTime;
		Duration _mPausedTime;
		Duration _mPausedSinceSign;
		bool _mStopped;
	};
}
