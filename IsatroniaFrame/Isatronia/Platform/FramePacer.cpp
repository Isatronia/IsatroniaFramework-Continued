//--------------------------------------------------------------------------------------
// File: FramePacer.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "FramePacer.h"

#include <stdexcept>

namespace Isatronia::Windows
{
	FramePacer::FramePacer(unsigned __int32 targetFps)
		: _mTargetFps(targetFps),
		  _mEpoch(Framework::Clock::now()),
		  _mNextDeadline(_mEpoch),
		  _mNextStep(1),
		  _mOverrunCount(0),
		  _mPaused(false)
	{
		if (0 == targetFps)
		{
			throw std::invalid_argument("FramePacer target FPS must be greater than zero.");
		}
		_mNextDeadline = computeDeadline(1);
	}

	void FramePacer::setTargetFrameRate(unsigned __int32 targetFps)
	{
		setTargetFrameRate(targetFps, Framework::Clock::now());
	}

	void FramePacer::setTargetFrameRate(unsigned __int32 targetFps, Framework::TimePoint now)
	{
		if (0 == targetFps)
		{
			throw std::invalid_argument("FramePacer target FPS must be greater than zero.");
		}
		_mTargetFps = targetFps;
		if (!_mPaused)
		{
			_mEpoch = now;
			_mNextStep = 1;
			_mNextDeadline = computeDeadline(1);
		}
	}

	unsigned __int32 FramePacer::targetFrameRate() const
	{
		return _mTargetFps;
	}

	Framework::Duration FramePacer::frameInterval() const
	{
		static_assert(1 == Framework::Clock::period::num, "Expected unit numerator steady_clock period.");
		constexpr unsigned __int64 ticksPerSecond = static_cast<unsigned __int64>(Framework::Clock::period::den);
		const unsigned __int64 fps = static_cast<unsigned __int64>(_mTargetFps);
		const unsigned __int64 ticks = (ticksPerSecond + (fps / 2)) / fps;
		return Framework::Duration(static_cast<Framework::Duration::rep>(ticks));
	}

	void FramePacer::reset()
	{
		reset(Framework::Clock::now());
	}

	void FramePacer::reset(Framework::TimePoint now)
	{
		_mPaused = false;
		_mEpoch = now;
		_mNextStep = 1;
		_mNextDeadline = computeDeadline(1);
		_mOverrunCount = 0;
	}

	void FramePacer::pause()
	{
		pause(Framework::Clock::now());
	}

	void FramePacer::pause(Framework::TimePoint now)
	{
		(void)now;
		_mPaused = true;
	}

	void FramePacer::resume()
	{
		resume(Framework::Clock::now());
	}

	void FramePacer::resume(Framework::TimePoint now)
	{
		if (_mPaused)
		{
			// Re-anchor to resume time so paused frames are never replayed.
			_mPaused = false;
			_mEpoch = now;
			_mNextStep = 1;
			_mNextDeadline = computeDeadline(1);
		}
	}

	bool FramePacer::isPaused() const
	{
		return _mPaused;
	}

	Framework::TimePoint FramePacer::nextDeadline() const
	{
		return _mNextDeadline;
	}

	Framework::Duration FramePacer::timeUntilNextFrame() const
	{
		return timeUntilNextFrame(Framework::Clock::now());
	}

	Framework::Duration FramePacer::timeUntilNextFrame(Framework::TimePoint now) const
	{
		if (_mPaused || now >= _mNextDeadline)
		{
			return Framework::Duration::zero();
		}
		return _mNextDeadline - now;
	}

	bool FramePacer::tryConsumeFrame()
	{
		return tryConsumeFrame(Framework::Clock::now());
	}

	bool FramePacer::tryConsumeFrame(Framework::TimePoint now)
	{
		if (_mPaused || now < _mNextDeadline)
		{
			return false;
		}
		const Framework::TimePoint followingDeadline = computeDeadline(_mNextStep + 1);
		if (now >= followingDeadline)
		{
			// Missed at least one full subsequent frame: re-anchor to avoid catch-up bursts.
			++_mOverrunCount;
			_mEpoch = now;
			_mNextStep = 1;
			_mNextDeadline = computeDeadline(1);
		}
		else
		{
			// Keep advancing relative to _mEpoch to prevent cumulative rounding drift.
			++_mNextStep;
			_mNextDeadline = followingDeadline;
		}
		return true;
	}

	unsigned __int64 FramePacer::overrunCount() const
	{
		return _mOverrunCount;
	}

	Framework::TimePoint FramePacer::computeDeadline(unsigned __int64 step) const
	{
		static_assert(1 == Framework::Clock::period::num, "Expected unit numerator steady_clock period.");
		constexpr unsigned __int64 ticksPerSecond = static_cast<unsigned __int64>(Framework::Clock::period::den);
		const unsigned __int64 fps = static_cast<unsigned __int64>(_mTargetFps);
		const unsigned __int64 wholeSeconds = step / fps;
		const unsigned __int64 remSteps = step % fps;
		const unsigned __int64 remTicks = (remSteps * ticksPerSecond + (fps / 2)) / fps;
		const unsigned __int64 totalTicks = wholeSeconds * ticksPerSecond + remTicks;
		return _mEpoch + Framework::Duration(static_cast<Framework::Duration::rep>(totalTicks));
	}
}
