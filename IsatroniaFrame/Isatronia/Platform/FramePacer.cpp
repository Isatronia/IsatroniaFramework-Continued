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
	namespace
	{
		void ValidateTargetFrameRate(unsigned __int32 _FPS)
		{
			if (0 == _FPS)
			{
				throw std::invalid_argument("FramePacer target FPS must be greater than zero.");
			}
			if (static_cast<unsigned __int64>(FramePacer::maxTargetFrameRate()) < static_cast<unsigned __int64>(_FPS))
			{
				throw std::invalid_argument("FramePacer target FPS exceeds clock resolution.");
			}
		}
	}

	FramePacer::FramePacer(unsigned __int32 _FPS)
		: _mTargetFps(0),
		  _mEpoch(Framework::Clock::now()),
		  _mNextDeadline(_mEpoch),
		  _mNextStep(1),
		  _mOverrunCount(0),
		  _mPaused(false)
	{
		ValidateTargetFrameRate(_FPS);
		_mTargetFps = _FPS;
		_mNextDeadline = computeDeadline(1);
	}

	void FramePacer::setTargetFrameRate(unsigned __int32 _FPS)
	{
		setTargetFrameRate(_FPS, Framework::Clock::now());
	}

	void FramePacer::setTargetFrameRate(unsigned __int32 _FPS, Framework::TimePoint _NOW)
	{
		ValidateTargetFrameRate(_FPS);
		_mTargetFps = _FPS;
		if (!_mPaused)
		{
			_mEpoch = _NOW;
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
		const unsigned __int64 fps = static_cast<unsigned __int64>(_mTargetFps);
		const unsigned __int64 ticks = (kTicksPerSecond + (fps / 2)) / fps;
		return Framework::Duration(static_cast<Framework::Duration::rep>(ticks));
	}

	void FramePacer::reset()
	{
		reset(Framework::Clock::now());
	}

	void FramePacer::reset(Framework::TimePoint _NOW)
	{
		_mPaused = false;
		_mEpoch = _NOW;
		_mNextStep = 1;
		_mNextDeadline = computeDeadline(1);
		_mOverrunCount = 0;
	}

	void FramePacer::pause()
	{
		pause(Framework::Clock::now());
	}

	void FramePacer::pause(Framework::TimePoint _NOW)
	{
		(void)_NOW;
		_mPaused = true;
	}

	void FramePacer::resume()
	{
		resume(Framework::Clock::now());
	}

	void FramePacer::resume(Framework::TimePoint _NOW)
	{
		if (_mPaused)
		{
			// Re-anchor to resume time so paused frames are never replayed.
			_mPaused = false;
			_mEpoch = _NOW;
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

	Framework::Duration FramePacer::timeUntilNextFrame(Framework::TimePoint _NOW) const
	{
		if (_mPaused || _NOW >= _mNextDeadline)
		{
			return Framework::Duration::zero();
		}
		return _mNextDeadline - _NOW;
	}

	bool FramePacer::tryConsumeFrame()
	{
		return tryConsumeFrame(Framework::Clock::now());
	}

	bool FramePacer::tryConsumeFrame(Framework::TimePoint _NOW)
	{
		if (_mPaused || _NOW < _mNextDeadline)
		{
			return false;
		}
		const Framework::TimePoint followingDeadline = computeDeadline(_mNextStep + 1);
		if (_NOW >= followingDeadline)
		{
			// Skip Missed Frames: preserve _mEpoch and advance in O(1) to the first deadline strictly after _NOW.
			++_mOverrunCount;
			const unsigned __int64 elapsedTicks = static_cast<unsigned __int64>((_NOW - _mEpoch).count());
			const unsigned __int64 elapsedWholeSeconds = elapsedTicks / kTicksPerSecond;
			const unsigned __int64 elapsedRemTicks = elapsedTicks % kTicksPerSecond;
			const unsigned __int64 fps = static_cast<unsigned __int64>(_mTargetFps);
			unsigned __int64 nextStep = elapsedWholeSeconds * fps
				+ (elapsedRemTicks * fps) / kTicksPerSecond;
			if (nextStep <= _mNextStep + 1)
			{
				nextStep = _mNextStep + 2;
			}
			while (computeDeadline(nextStep) <= _NOW)
			{
				++nextStep;
			}
			while (nextStep > _mNextStep + 2 && computeDeadline(nextStep - 1) > _NOW)
			{
				--nextStep;
			}
			_mNextStep = nextStep;
			_mNextDeadline = computeDeadline(_mNextStep);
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

	Framework::TimePoint FramePacer::computeDeadline(unsigned __int64 _STEP) const
	{
		const unsigned __int64 fps = static_cast<unsigned __int64>(_mTargetFps);
		const unsigned __int64 wholeSeconds = _STEP / fps;
		const unsigned __int64 remSteps = _STEP % fps;
		const unsigned __int64 remTicks = (remSteps * kTicksPerSecond + (fps / 2)) / fps;
		const unsigned __int64 totalTicks = wholeSeconds * kTicksPerSecond + remTicks;
		return _mEpoch + Framework::Duration(static_cast<Framework::Duration::rep>(totalTicks));
	}
}
