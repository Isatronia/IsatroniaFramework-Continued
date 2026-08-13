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
	{
		_baseTime = GetTickCount64();
		return;
	}

	//return total time sence the Timer been setted up
	__int64 Timer::totalTime()
	{
		return GetTickCount64() - _baseTime;
	}

	__int64 Timer::deltaTime()
	{
		return GetTickCount64() - _prevTime;
	}

	void Timer::reset()
	{
		_baseTime = GetTickCount64();
	}

	void Timer::start()
	{
		if ( _stopped )
		{
			_stopped = false;
		}
	}

	void Timer::stop()
	{
		if ( !_stopped )
		{
			_stopped = true;
		}
	}

	void Timer::sign()
	{
		_prevTime = GetTickCount64();
	}

	void Timer::frameBegin()
	{
		_timeOfThisFrime = GetTickCount64();
		return;
	}
}