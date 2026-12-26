//--------------------------------------------------------------------------------------
// File: Timer.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Timer.h"

namespace Isatronia::Framework
{
	Timer::Timer()
		: Timer(Clock::now())
	{
	}

	Timer::Timer(TimePoint initialTime)
		: _mBaseTime(initialTime),
		  _mPrevTime(initialTime),
		  _mStopTime(initialTime),
		  _mFrameBeginTime(initialTime),
		  _mPausedTime(Duration::zero()),
		  _mPausedSinceSign(Duration::zero()),
		  _mStopped(false)
	{
	}

	Duration Timer::totalTime() const
	{
		return totalTime(Clock::now());
	}

	Duration Timer::totalTime(TimePoint now) const
	{
		const TimePoint effectiveNow = _mStopped ? _mStopTime : now;
		if ( effectiveNow <= _mBaseTime )
		{
			return Duration::zero();
		}
		const Duration elapsed = effectiveNow - _mBaseTime;
		return ( elapsed > _mPausedTime ) ? ( elapsed - _mPausedTime ) : Duration::zero();
	}

	Duration Timer::deltaTime() const
	{
		return deltaTime(Clock::now());
	}

	Duration Timer::deltaTime(TimePoint now) const
	{
		const TimePoint effectiveNow = _mStopped ? _mStopTime : now;
		if ( effectiveNow <= _mPrevTime )
		{
			return Duration::zero();
		}
		const Duration elapsed = effectiveNow - _mPrevTime;
		return ( elapsed > _mPausedSinceSign ) ? ( elapsed - _mPausedSinceSign ) : Duration::zero();
	}

	Duration Timer::pausedTime() const
	{
		return pausedTime(Clock::now());
	}

	Duration Timer::pausedTime(TimePoint now) const
	{
		if ( _mStopped && now > _mStopTime )
		{
			return _mPausedTime + ( now - _mStopTime );
		}
		return _mPausedTime;
	}

	TimePoint Timer::frameBeginTime() const
	{
		return _mFrameBeginTime;
	}

	bool Timer::isStopped() const
	{
		return _mStopped;
	}

	void Timer::reset()
	{
		reset(Clock::now());
	}

	void Timer::reset(TimePoint now)
	{
		_mBaseTime = now;
		_mPrevTime = now;
		_mStopTime = now;
		_mFrameBeginTime = now;
		_mPausedTime = Duration::zero();
		_mPausedSinceSign = Duration::zero();
		_mStopped = false;
	}

	void Timer::start()
	{
		start(Clock::now());
	}

	void Timer::start(TimePoint now)
	{
		if ( _mStopped )
		{
			const Duration pauseSpan = ( now > _mStopTime ) ? ( now - _mStopTime ) : Duration::zero();
			_mPausedTime += pauseSpan;
			_mPausedSinceSign += pauseSpan;
			_mStopped = false;
		}
	}

	void Timer::stop()
	{
		stop(Clock::now());
	}

	void Timer::stop(TimePoint now)
	{
		if ( !_mStopped )
		{
			_mStopTime = now;
			_mStopped = true;
		}
	}

	void Timer::sign()
	{
		sign(Clock::now());
	}

	void Timer::sign(TimePoint now)
	{
		// Pin mark at stop timestamp when stopped so ongoing pause stays excluded after start().
		_mPrevTime = _mStopped ? _mStopTime : now;
		_mPausedSinceSign = Duration::zero();
	}

	void Timer::frameBegin()
	{
		frameBegin(Clock::now());
	}

	void Timer::frameBegin(TimePoint now)
	{
		_mFrameBeginTime = now;
	}
}