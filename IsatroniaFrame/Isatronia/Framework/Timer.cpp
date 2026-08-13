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
		mBaseTime = GetTickCount64();
		return;
	}

	//return total time sence the Timer been setted up
	__int64 Timer::totalTime()
	{
		return GetTickCount64() - mBaseTime;
	}

	__int64 Timer::deltaTime()
	{
		return GetTickCount64() - mPrevTime;
	}

	void Timer::reset()
	{
		mBaseTime = GetTickCount64();
	}

	void Timer::start()
	{
		if ( mStopped )
		{
			mStopped = false;
		}
	}

	void Timer::stop()
	{
		if ( !mStopped )
		{
			mStopped = true;
		}
	}

	void Timer::sign()
	{
		mPrevTime = GetTickCount64();
	}

	void Timer::frameBegin()
	{
		mTimeOfThisFrime = GetTickCount64();
		return;
	}
}